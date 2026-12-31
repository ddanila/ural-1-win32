#include "debug.h"

/* U1S v1. The target is little-endian i386. Each scalar is explicitly
   widened to 32 or 64 bits. No compiler layout or host handles on disk. */
static uint32_t sum1, sum2;
int state_bytes(FILE *f, void *data, unsigned len, int load)
{
    BYTE *p = data;
    if ((load ? fread(data, 1, len, f) : fwrite(data, 1, len, f)) != len)
        return 0;
    while (len--) {
        sum1 = (sum1 + *p++) % 65521;
        sum2 = (sum2 + sum1) % 65521;
    }
    return 1;
}
#define BYTES(p, n)                                                                                \
    do {                                                                                           \
        if (!state_bytes(f, p, n, load))                                                           \
            return 0;                                                                              \
    } while (0)
#define FIELD(x, limit)                                                                            \
    do {                                                                                           \
        uint32_t val = (x);                                                                        \
        BYTES(&val, 4);                                                                            \
        if (val > (unsigned)(limit))                                                               \
            return 0;                                                                              \
        if (load)                                                                                  \
            (x) = val;                                                                             \
    } while (0)
#define BIG(x)                                                                                     \
    do {                                                                                           \
        uint64_t v = (x);                                                                          \
        BYTES(&v, 8);                                                                              \
        if (load)                                                                                  \
            (x) = v;                                                                               \
    } while (0)
#define FLAG(x) FIELD(x, 1)
static int media(FILE *f, int load, struct ural1_media *d, int mag)
{
    unsigned i, j;
    FIELD(d->capacity, mag ? 256 : 128);
    FIELD(d->count, d->capacity);
    FLAG(d->writable);
    if (!d->capacity)
        return !d->writable;
    if (load) {
        d->zones = calloc(d->capacity, sizeof *d->zones);
        if (!d->zones)
            return 0;
    }
    for (i = 0; i < d->count; i++) {
        struct ural1_zone *z = d->zones + i;
        FIELD(z->number, mag ? 01177 : 0177);
        FIELD(z->count, mag ? 2048 : 2068);
        FIELD(z->cells, 2068);
        if (!z->count || !z->cells || z->count > 2 * z->cells)
            return 0;
        for (j = 0; j < i; j++)
            if (d->zones[j].number == z->number)
                return 0;
        for (j = 0; j < z->count; j++) {
            if (mag)
                FIELD(z->halves[j], 0777777);
            else {
                BIG(z->rows[j]);
                if (z->rows[j] >> 40)
                    return 0;
            }
        }
    }
    return 1;
}
static int safe_transfer(const struct ural1 *m)
{
    unsigned i, width = (m->start & 04000) ? 2 : 1;
    int punch = m->device == URAL1_PUNCH;
    const struct ural1_media *d = punch ? &m->punched : &m->magnetic;
    if (!m->device)
        return 1;
    if (m->seeking)
        return !m->progress;
    if (m->device == URAL1_RECORD && m->length > (width == 2 ? 03774u : 03772u))
        return 0;
    if (!m->length || m->progress >= m->length || m->length % width || m->progress % width ||
        !d->zones)
        return 0;
    for (i = 0; i < d->count; i++)
        if (d->zones[i].number == m->zone)
            return m->device == URAL1_RECORD ||
                   d->zones[i].count >= m->length / (punch ? width : 1);
    return m->device == URAL1_RECORD && d->count < d->capacity;
}
static int machine(FILE *f, int load, struct ural1 *m)
{
    unsigned i;
    struct ural1_transfer *t = &m->transfer;
    for (i = 0; i < 2048; i++)
        FIELD(m->drum[i], 0777777);
    FIELD(m->command, 0777777);
    FIELD(m->pc, 03777);
    FIELD(m->f, 07777);
    FIELD(m->keys, 0177);
    FIELD(m->decoder, 037);
    FIELD(m->response, URAL1_STOP);
    FIELD(m->stop, URAL1_MEDIA_ERROR);
    BIG(m->s);
    BIG(m->r);
    FIELD(m->extra, 077);
    FLAG(m->omega);
    FLAG(m->phi);
    FLAG(m->phi_latch);
    FLAG(m->drum_block);
    FLAG(m->magnetic_block);
    FLAG(m->stop_punch);
    FLAG(m->stop_magnetic);
    FLAG(m->address_stop);
    FLAG(m->repeat);
    FLAG(m->hold_command);
    FLAG(m->split);
    FLAG(m->panel_decimal);
    FLAG(m->printer_decimal);
    FLAG(m->perforate);
    FLAG(m->count_groups);
    FIELD(m->stop_address, 03777);
    FIELD(m->control_address, 07777);
    FIELD(m->print_mode, 2);
    BYTES(&m->print_count, 4);
    if (!media(f, load, &m->punched, 0) || !media(f, load, &m->magnetic, 1))
        return 0;
    FIELD(m->device, URAL1_RECORD);
    FIELD(m->zone, 07777);
    FIELD(m->progress, 2048);
    FIELD(m->length, 2049);
    FLAG(m->indexing);
    FLAG(m->equal_magnitudes);
    FIELD(m->phase, 3);
    FIELD(m->idle, URAL1_IDLE_RETRY);
    BIG(m->exponent);
    BIG(m->quotient);
    FLAG(m->initial);
    FLAG(m->seeking);
    FIELD(m->start, 07777);
    FIELD(m->origin, 03777);
    FIELD(m->original, 0777777);
    for (i = 0; i < 2048; i++)
        FIELD(m->recording[i], 0777777);
    BIG(m->elapsed);
    BIG(m->punched_position);
    BIG(m->magnetic_position);
    BIG(m->start_position);
    FIELD(m->cell_time, URAL1_CELL_MAX_NS);
    BYTES(&m->line_time, 4);
    BIG(m->printer_ready);
    BIG(m->tape_started);
    FIELD(t->kind, URAL1_RECORD);
    FLAG(t->full);
    FIELD(t->count, 2048);
    FIELD(t->last, 07777);
    BIG(t->cell);
    BIG(t->start);
    BIG(t->origin);
    BIG(t->zone);
    BIG(t->loop);
    BIG(t->sl);
    BIG(t->end);
    BIG(t->stop);
    BIG(t->done);
    for (i = 0; i < 4; i++)
        BIG(t->words[i]);
    BIG(t->s);
    BIG(t->r);
    BIG(t->lag);
    FIELD(t->coast, 15);
    FLAG(m->motion_set);
    for (i = 0; i < 2; i++) {
        FIELD(m->lag[i], URAL1_LAG_MAX_NS);
        FIELD(m->coast[i], URAL1_COAST_MAX_CELLS);
    }
    FLAG(m->sign);
    FIELD(m->r_extra, 077);
    FLAG(m->r_sign);
    return m->stop && m->cell_time >= URAL1_CELL_MIN_NS && m->line_time && safe_transfer(m) &&
           (!m->phase || m->decoder == 007 || m->decoder == 015 || m->decoder == 030);
}
/* The current instruction can span a save. Keep its origin and pre-state
   so the first completed trace row still describes the whole instruction. */
static int continuation(FILE *f, int load, Debug *d)
{
    Entry *e = &d->current;
    FIELD(d->skip, 2048);
    FIELD(d->target, 2048);
    BYTES(&e->tacts, 4);
    if (!e->tacts)
        return 1;
    BIG(e->before.s);
    BIG(e->before.r);
    FIELD(e->before.f, 07777);
    FIELD(e->before.flags, 15);
    BIG(e->start);
    FIELD(e->pc, 03777);
    FIELD(e->cmd, 0777777);
    FIELD(e->first, 03777);
    FIELD(e->last, 03777);
    FIELD(e->writes, 2048);
    FIELD(e->device, URAL1_RECORD);
    FIELD(e->zone, 07777);
    FIELD(e->output, URAL1_FEED);
    FIELD(e->idle, URAL1_IDLE_RETRY);
    return 1;
}
static int transfer_state(FILE *f, int load, Session *s, Debug *d)
{
    Rules *rules = &d->rules;
    char magic[4] = "U1S";
    unsigned i, version = 1;
    DWORD now = GetTickCount();
    uint32_t check;
    sum1 = 1;
    sum2 = 0;
    BYTES(magic, 4);
    BYTES(&version, 4);
    if (memcmp(magic, "U1S", 4) || version != 1 || !machine(f, load, &s->cpu))
        return 0;
    for (i = 0; i < CONTROLS; i++)
        FLAG(s->panel.key[i]);
    for (i = 0; i < 2; i++) {
        unsigned n = strlen(s->name[i]);
        FIELD(s->panel.selector[i], 11);
        FIELD(n, MAX_PATH - 1);
        BYTES(s->name[i], n);
        if (strlen(s->name[i]) != n)
            return 0;
    }
    FIELD(s->speed, FAST);
    FIELD(s->power, 4);
    FIELD(s->watch, 2);
    FLAG(s->erase);
    FLAG(s->changed);
    FIELD(s->flash, 3);
    FLAG(s->failed);
    BYTES(&s->held, 4);
#define AGE(x)                                                                                     \
    do {                                                                                           \
        DWORD age = now - s->x;                                                                    \
        BYTES(&age, 4);                                                                            \
        if (load)                                                                                  \
            s->x = now - age;                                                                      \
    } while (0)
    AGE(warm_start);
    AGE(watch_start);
    AGE(erase_start);
    AGE(flash_start);
    if (load)
        s->last_ms = now;
    if (!continuation(f, load, d))
        return 0;
    FIELD(rules->count, MAX_BREAKS);
    for (i = 0; i < rules->count; i++) {
        Break *b = rules->items + i;
        FIELD(b->first, 03777);
        FIELD(b->last, 03777);
        FLAG(b->write);
        FLAG(b->enabled);
        if (b->first > b->last || (!b->write && b->first != b->last))
            return 0;
    }
    if (!(load ? paper_stage(f) : paper_save(f)))
        return 0;
    check = (sum2 << 16) | sum1;
    if (load) {
        uint32_t stored;
        return fread(&stored, 4, 1, f) == 1 && stored == check && fgetc(f) == EOF && !ferror(f);
    }
    return fwrite(&check, 4, 1, f) == 1 && !ferror(f);
}
int snapshot_write(FILE *f)
{
    return !example.active && run.cpu.stop && transfer_state(f, 0, &run, dbg);
}
/* Keep a comparison baseline only. Tape pointers identify mounts and are
   never dereferenced here. Tape writes also advance the CPU. */
static char document[MAX_PATH];
static Session baseline;
static Rules baseline_rules;
static unsigned baseline_paper;
static int baseline_target, baseline_skip;
int document_dirty(void)
{
    return !example.active &&
           (paper_revision() != baseline_paper || run.speed != baseline.speed ||
            run.watch != baseline.watch || run.held != baseline.held ||
            run.power != baseline.power || run.erase != baseline.erase ||
            run.changed != baseline.changed ||
            memcmp(run.panel.key, baseline.panel.key, sizeof run.panel.key) ||
            memcmp(run.panel.selector, baseline.panel.selector, sizeof run.panel.selector) ||
            strcmp(run.name[0], baseline.name[0]) || strcmp(run.name[1], baseline.name[1]) ||
            dbg->target != baseline_target || dbg->skip != baseline_skip ||
            dbg->rules.count != baseline_rules.count ||
            memcmp(dbg->rules.items, baseline_rules.items, dbg->rules.count * sizeof(Break)) ||
            memcmp(&run.cpu, &baseline.cpu, sizeof run.cpu));
}
void document_title(void)
{
    char text[MAX_PATH + 32], old[MAX_PATH + 32];
    const char *name = strrchr(document, '\\');
    if (!desk_window || example.active)
        return;
    sprintf(text, "Ural-1%s%s%s", *document ? " - " : "", name ? name + 1 : document,
            document_dirty() ? " *" : "");
    GetWindowText(desk_window, old, sizeof old);
    if (strcmp(text, old))
        SetWindowText(desk_window, text);
}
void document_reset(const char *path)
{
    if (path != document)
        lstrcpyn(document, path, sizeof document);
    baseline = run;
    baseline_rules = dbg->rules;
    baseline_target = dbg->target;
    baseline_skip = dbg->skip;
    baseline_paper = paper_revision();
    paper_preserved();
    document_title();
}
static int save_document(const char *path)
{
    if (!save_file(desk_window, path, snapshot_write))
        return 0;
    document_reset(path);
    remember(3, document);
    message("Session saved.");
    return 1;
}
int document_leave(void)
{
    if (*document && document_dirty()) {
        char question[MAX_PATH + 120];
        int answer;
        sprintf(question,
                "Save changes to %s?\nNo discards session changes. Cancel returns to the console.",
                document);
        answer = MessageBox(desk_window, question, "Save session",
                            MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION);
        if (answer == IDCANCEL || (answer == IDYES && !save_document(document)) ||
            (answer != IDYES && answer != IDNO))
            return 0;
    }
    return paper_confirm();
}
static int load_document(FILE *f, int prompt, const char *path)
{
    Session *s;
    Debug *d;
    int ok = 0;
    if (example.active || !run.cpu.stop) {
        if (path)
            fclose(f);
        return 0;
    }
    s = calloc(1, sizeof *s);
    d = calloc(1, sizeof *d);
    if (!s || !d) {
        if (path)
            fclose(f);
        free(s);
        free(d);
        return 0;
    }
    ok = transfer_state(f, 1, s, d);
    if (path)
        fclose(f);
    if (ok) {
        int same = path && !lstrcmpi(path, document) && document_dirty();
        if (prompt &&
            (MessageBox(desk_window,
                        "Replace the console and its paper? This closes any trace recording.",
                        "Open session", MB_YESNO | MB_DEFBUTTON2) != IDYES ||
             (run.cpu.device == URAL1_RECORD &&
              MessageBox(desk_window,
                         "Discard the unfinished recording? Choose No to return and finish it.",
                         "Open session", MB_YESNO | MB_DEFBUTTON2) != IDYES) ||
             !document_leave() || (same && !document_dirty()) || !safe_to_close()))
            ok = -1;
        else {
            DWORD now = GetTickCount(), delta = now - s->last_ms;
            free(run.cpu.punched.zones);
            free(run.cpu.magnetic.zones);
            run = *s;
            run.detached = 1;
            run.warm_start += delta;
            run.watch_start += delta;
            run.erase_start += delta;
            run.flash_start += delta;
            debug_record(NULL);
            debug_clear();
            debug_reset();
            dbg->rules = d->rules;
            dbg->current = d->current;
            dbg->skip = d->skip;
            dbg->target = d->target;
            rebase(now);
            project(now);
            ok = 1;
        }
    }
    paper_finish(ok == 1);
    if (ok != 1) {
        free(s->cpu.punched.zones);
        free(s->cpu.magnetic.zones);
    }
    free(d);
    free(s);
    return ok;
}
int snapshot_load(FILE *f, int prompt) { return load_document(f, prompt, NULL); }
void snapshot_dialog(int save, const char *file)
{
    char path[MAX_PATH] = "", reason[MAX_PATH + 160];
    FILE *f;
    unsigned version;
    char tag[4];
    int ok;
    if (example.active || !run.cpu.stop) {
        message("Stop the operator console first.");
        return;
    }
    if (file)
        lstrcpyn(path, file, MAX_PATH);
    else if (save == 1 && *document)
        strcpy(path, document);
    else if (!choose_file(desk_window, path, 3, save))
        return;
    if (save) {
        save_document(path);
        return;
    }
    f = fopen(path, "rb");
    if (!f) {
        sprintf(reason, "Cannot open %s. Check the path, drive and read permissions.", path);
    } else if (fread(tag, 1, 4, f) != 4 || memcmp(tag, "U1S", 4) || fread(&version, 4, 1, f) != 1) {
        fclose(f);
        strcpy(reason, "Missing or damaged U1S session header. Choose a valid session file.");
    } else if (version != 1) {
        fclose(f);
        sprintf(reason, "Session version %u is unsupported. This application reads U1S version 1.",
                version);
    } else {
        rewind(f);
        ok = load_document(f, 1, path);
        if (ok == 1) {
            document_reset(path);
            remember(3, path);
            message("Restored. Use Save As for the restored magnetic tape.");
        }
        if (ok)
            return;
        strcpy(reason, "Session data could not be validated. Check file integrity, memory and "
                       "temporary disk space.");
    }
    MessageBox(desk_window, reason, "Open session", MB_ICONEXCLAMATION);
}
