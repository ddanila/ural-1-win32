#include "debug.h"
Session run;
static struct ural1 *const m = &run.cpu;
static ConsoleState *const p = &run.panel;

void octal(char *s, uint64_t v, int n)
{
    s[n] = 0;
    while (n) {
        s[--n] = '0' + (v & 7);
        v >>= 3;
    }
}
void warning(const char *s) { lstrcpyn(run.alert, s, sizeof run.alert); }
void message(const char *s)
{
    lstrcpyn(run.note, s, sizeof run.note);
    run.notice_ms = GetTickCount();
}
const char *stop_label(unsigned stop)
{
    static const char *stops[] = {
        "Running",    "Halt",         "Overflow",       "Unsupported instruction or range",
        "Stopped",    "Address stop", "Tape interlock", "Write protected",
        "Media error"};
    return stop < sizeof(stops) / sizeof(stops[0]) ? stops[stop] : "Unknown stop";
}
const char *reason(void)
{
    if (*dbg->hit && m->stop == URAL1_PAUSED && run.power == 4 && !run.failed)
        return dbg->hit;
    if (run.power < 4)
        return run.power == 2 ? "Heating" : run.power == 3 ? "Bias ready" : "Power off";
    if (run.failed)
        return "Printer storage error";
    return stop_label(m->stop);
}
void rebase(DWORD now)
{
    run.last_ms = now;
    run.slow_ms = now - 160;
    run.due = m->elapsed;
    memset(&run.exposure, 0, sizeof run.exposure);
}
static void cancel_erase(void)
{
    run.erase = 0;
    p->key[ERASE_LEFT] = p->key[ERASE_RIGHT] = 0;
}
static void power(int level, DWORD now)
{
    int i, old = run.power;
    run.power = level;
    for (i = 0; i < 3; i++)
        p->key[POWER + i * 2] = level >= (i == 2 ? 4 : i + 1);
    if (level < 4) {
        ural1_pause(m);
        cancel_erase();
    } else if (old < 4) {
        ural1_reset(m);
        debug_reset();
    }
    if (level == 2 && old != 2)
        run.warm_start = now;
    rebase(now);
}
void fresh(void)
{
    struct ural1_media a = m->punched, b = m->magnetic;
    memset(m, 0, sizeof *m);
    m->punched = a;
    m->magnetic = b;
    memset(p->key, 0, sizeof p->key);
    cancel_erase();
    run.flash = 0;
    run.alert[0] = 0;
    p->selector[0] = 3;
    p->selector[1] = 0;
    ural1_reset(m);
    power(4, GetTickCount());
    debug_reset();
}
static uint64_t entry(int number)
{
    int col, j;
    uint64_t v = 0;
    for (col = number ? 6 : 0; col < (number ? 18 : 6); col++) {
        v <<= 3;
        for (j = 0; j < 8; j++)
            if (p->key[col * 8 + j])
                v |= j;
    }
    if (number && p->key[SIGN_MINUS])
        v |= UINT64_C(1) << 35;
    return v;
}
static unsigned switches(int first, int n)
{
    unsigned v = 0;
    while (n--) {
        v = (v << 1) | p->key[first + n];
    }
    return v;
}
static void apply_keys(void)
{
    BYTE *k = p->key;
    m->keys = switches(TRANSFER, 7);
    m->control_address = switches(INSPECT, 12);
    m->stop_address = switches(ADDRESS, 11);
    m->address_stop = k[ADDRESS_ENABLE];
    m->response = k[BLOCK_PHI] ? URAL1_BLOCK : k[STOP_PHI] ? URAL1_STOP : URAL1_SKIP;
    m->drum_block = k[DRUM_LOCK];
    m->magnetic_block = k[MAG_LOCK];
    m->stop_punch = k[TAPE_STOP];
    m->stop_magnetic = k[MAG_STOP];
    m->repeat = k[REPEAT_KEY];
    m->hold_command = k[HOLD];
    m->panel_decimal = k[DECIMAL_KEY];
    m->print_mode = k[PRINT_I] ? 1 : k[PRINT_II] ? 2 : 0;
}
static void consume(struct ural1_event e, DWORD now)
{
    if (e.committed && !example.active)
        run.changed = 1;
    if (e.output == URAL1_PRINT || e.listing) {
        run.flash = e.perforate ? 3 : 2;
        run.flash_start = now;
    }
    if (e.output == URAL1_PRINT || e.listing || e.result)
        sound_event(SND_PRINT);
    if (e.output == URAL1_FEED)
        sound_event(SND_FEED);
    if ((e.output || e.listing || e.result) && !print_event(&e)) {
        run.failed = 1;
        ural1_pause(m);
        warning("Printer full. Save all to include pending lines, then tear off paper.");
    }
}
static const char *blocked(int id)
{
    if (!example_allows(id))
        return "Return to console to change the machine.";
    if (id == DIAL1 || id == DIAL2 || id == WATCH || id == WATCH_RESET || id == POWER_OFF ||
        id == RESTORE_POWER)
        return NULL;
    if (id >= POWER && id < POWER + 6) {
        if (id == POWER + 2 && !run.power)
            return "Turn on mains first.";
        if (id == POWER + 4 && run.power < 3)
            return run.power == 2 ? "Wait for bias." : "Turn on mains and heaters first.";
        return NULL;
    }
    if (run.power < 4)
        return "Restore power or complete the power sequence.";
    if (run.failed && (id == RUN || id == STEP || id == TACT || id == PRINT_SUM || id == INITIAL))
        return "Save paper and tear off the roll.";
    if ((id == ENTER_LEFT || id == SKIP || id == STEP || id == TACT || id == ERASE_LEFT ||
         id == ERASE_RIGHT || id == ENTER_RIGHT) &&
        !m->stop)
        return "Stop with F6 first.";
    if (id == STEP && (m->device || (!m->idle && !m->phase && m->print_mode != 1 &&
                                     ((m->command >> 12) & 037) == 031)))
        return "Group transfer. Use Run or F8 for one tact.";
    if ((id == ENTER_LEFT || id == SKIP) && (m->device || m->phase))
        return "Finish the instruction or reset first.";
    return NULL;
}
int available(int id) { return !blocked(id); }
/* Deliver the real machine stop to the verifier before applying a watchpoint. */
static int one_tact(DWORD now, struct ural1_lamps *lamps, int stepping)
{
    struct ural1_event e;
    debug_before(stepping);
    if (m->stop)
        return 0;
    {
        enum ural1_device before = m->device;
        e = ural1_tact_lamps(m, NULL, lamps);
        if (before != m->device)
            sound_event(SND_TAPE);
        if (m->stop)
            sound_event(SND_RELAY);
    }
    debug_after(&e);
    consume(e, now);
    if (example.active)
        example_tick(&e, now);
    if (*dbg->hit && !m->stop)
        ural1_pause(m);
    return e.done;
}
void action(int id, DWORD now)
{
    BYTE *k = p->key;
    int index;
    if (!available(id)) {
        message(blocked(id));
        return;
    }
    if (id < SIGN_PLUS) {
        memset(k + (id / 8) * 8, 0, 8);
        k[id] = 1;
        return;
    }
    if (id >= POWER && id < POWER + 6) {
        index = (id - POWER) / 2;
        if (id & 1)
            power(min(run.power, index == 2 ? 3 : index), now);
        else if (index == 0 && run.power == 0)
            power(1, now);
        else if (index == 1 && run.power == 1)
            power(2, now);
        else if (index == 2)
            power(4, now);
        return;
    }
    switch (id) {
    case WATCH:
        if (run.watch == 1) {
            run.held = now - run.watch_start;
            run.watch = 2;
        } else if (run.watch == 2) {
            run.held = 0;
            run.watch = 0;
        } else {
            run.watch_start = now;
            run.watch = 1;
        }
        return;
    case WATCH_RESET:
        run.watch = run.held = 0;
        return;
    case DIAL1:
    case DIAL2:
        index = id - DIAL1;
        p->selector[index] = (p->selector[index] + 1) % 12;
        return;
    case POWER_OFF:
        power(0, now);
        return;
    case RESTORE_POWER:
        power(4, now);
        return;
    case SIGN_PLUS:
    case SIGN_MINUS:
        k[SIGN_PLUS] = id == SIGN_PLUS;
        k[SIGN_MINUS] = id == SIGN_MINUS;
        return;
    case CLEAR_LEFT:
        memset(k, 0, 48);
        return;
    case CLEAR_RIGHT:
        memset(k + 48, 0, 98);
        return;
    case ENTER_LEFT:
        ural1_enter_command(m, (unsigned)entry(0));
        return;
    case ENTER_RIGHT:
        ural1_enter_number(m, entry(1));
        return;
    case ERASE_LEFT:
    case ERASE_RIGHT:
        k[id] = !k[id];
        run.erase = k[ERASE_LEFT] && k[ERASE_RIGHT];
        run.erase_start = now;
        message(run.erase ? "Erasing in one second. Click either button to cancel."
                          : "Latch both erase buttons to clear the drum.");
        return;
    case INITIAL:
        cancel_erase();
        if (example.active)
            example.started = 1;
        debug_reset();
        ural1_initial_start(m);
        break;
    case RUN:
        cancel_erase();
        ural1_resume(m);
        break;
    case STOP_KEY:
        ural1_pause(m);
        break;
    case RESET:
        debug_reset();
        cancel_erase();
        ural1_reset(m);
        break;
    case SKIP:
        ural1_enter_command(m, 0);
        message("Command cleared. Step to skip.");
        break;
    case CLEAR_PHI:
        ural1_clear_phi(m);
        message("Overflow memory cleared. The panel shows arithmetic phi.");
        return;
    case PRINT_SUM:
        consume(ural1_print(m), now);
        return;
    case STEP:
        cancel_erase();
        ural1_resume(m);
        while (!m->stop && !one_tact(now, NULL, 1) && !m->idle && !m->split) {
        }
        ural1_pause(m);
        break;
    case TACT:
        cancel_erase();
        ural1_resume(m);
        if (!m->stop)
            one_tact(now, NULL, 1);
        ural1_pause(m);
        break;
    case SPLIT:
        m->split = !m->split;
        return;
    case PR_DEC:
        m->printer_decimal = !m->printer_decimal;
        return;
    case PUNCH_OUTPUT:
        m->perforate = !m->perforate;
        return;
    case GROUP_COUNT:
        m->count_groups = !m->count_groups;
        return;
    default:
        if (id >= CONTROLS)
            return;
        k[id] = !k[id];
        if (id == PRINT_I)
            k[PRINT_II] = 0;
        if (id == PRINT_II)
            k[PRINT_I] = 0;
        apply_keys();
        return;
    }
    rebase(now);
}
/* Integer wall-clock deltas survive DWORD wrap. The emulated clock can
   advance by a whole mechanical wait in one tact. Keep that debt until
   wall time catches up, even on an otherwise idle timer tick. */
void advance(DWORD now)
{
    DWORD delta = now - run.last_ms, start = GetTickCount();
    int n;
    run.last_ms = now;
    if (run.power == 2 && now - run.warm_start >= (run.speed == REAL_TIME ? 150000UL : 5000UL)) {
        power(3, now);
        message("Bias ready. Turn on anode supply.");
    }
    if (run.erase && now - run.erase_start >= 1000) {
        ural1_erase(m, 1, 1, 1000);
        debug_sync();
        cancel_erase();
        message("Drum cleared.");
    }
    if (run.power != 4 || m->stop || run.failed)
        return;
    if (delta > 500)
        delta = 50;
    run.due += (uint64_t)delta * 1000000;
    if (run.speed == SLOW && now - run.slow_ms < (m->device ? 30UL : 160UL))
        return;
    run.slow_ms = now;
    /* Leave time for the operator to see and pause short jobs. */
    int budget = 512;
    if (example.active && example.id < WORKS && run.speed == FAST) {
        const Bundle *b = catalog[example.id].bundle;
        budget = (example.translating ? b->translation : b->tacts) < 1500 ? 24 : 128;
    }
    for (n = 0; n < budget && !m->stop; n++) {
        if (run.speed == REAL_TIME && m->elapsed >= run.due)
            break;
        one_tact(now, run.speed == SLOW ? NULL : &run.exposure, 0);
        if (run.speed == SLOW && (!m->device || n == 23))
            break;
        if (GetTickCount() - start >= 12)
            break;
    }
    if (run.due > m->elapsed)
        run.due = m->elapsed;
}
static void bits(int id, int count, uint64_t v, const uint64_t *lit)
{
    int i;
    for (i = 0; i < count; i++) {
        if (lit && run.speed != SLOW && run.exposure.total && !m->stop)
            p->lamp[id + i] = (BYTE)((lit[i] * 255 + run.exposure.total - 1) / run.exposure.total);
        else
            p->lamp[id + i] = ((v >> i) & 1) ? 255 : 0;
    }
}
void project(DWORD now)
{
    SYSTEMTIME t;
    int a = p->selector[0];
    BYTE *modes = p->lamp + MODES;
    int i;
    p->pressed = -1;
    for (i = 0; i < CONTROLS; i++)
        p->disabled[i] = !available(i);
    GetLocalTime(&t);
    p->hour = t.wHour % 12;
    p->minute = t.wMinute;
    p->second = t.wSecond;
    p->watch = ((run.watch == 1 ? now - run.watch_start : run.held) / 1000) % 60;
    p->volts = !run.power ? 0 : a < 3 ? 127 : a < 9 ? 220 : run.power == 4 ? 140 : 0;
    if (run.flash && now - run.flash_start >= 160)
        run.flash = 0;
    if (run.power < 4) {
        memset(p->lamp, 0, LAMPS);
        return;
    }
    if (m->stop || run.speed == SLOW || run.exposure.total) {
        bits(SUM, 37, m->s, run.exposure.s);
        bits(REG, 36, m->r, run.exposure.r);
        bits(COMMAND, 18, m->command, run.exposure.command);
        bits(PC, 11, m->pc, run.exposure.counter);
        bits(OP, 5, m->decoder, run.exposure.decoder);
        bits(PHI, 1, m->phi, &run.exposure.phi);
        bits(OMEGA, 1, m->omega, &run.exposure.omega);
    }
    bits(CONTROL, 36, ural1_control(m), NULL);
    memset(&run.exposure, 0, sizeof run.exposure);
    modes[0] = m->device == URAL1_PLAY || m->device == URAL1_RECORD;
    modes[1] = m->device == URAL1_PUNCH;
    modes[2] = run.flash == 2;
    modes[3] = run.flash == 3;
    modes[4] = m->print_mode == 1;
    modes[5] = m->print_mode == 2;
    modes[6] = m->repeat;
    modes[7] = !!m->stop;
    modes[8] = 0;
    modes[9] = m->stop == URAL1_INTERLOCK && m->device != URAL1_PUNCH;
    modes[10] = m->stop == URAL1_INTERLOCK && m->device == URAL1_PUNCH;
    modes[11] = 0;
    modes[12] = m->hold_command;
    modes[13] = m->drum_block;
    modes[14] = m->magnetic_block;
    modes[15] = m->response == URAL1_BLOCK;
    for (a = 0; a < 16; a++)
        modes[a] *= 255;
}
void control_hint(int id, char *buf)
{
    static const char *names[] = {"Positive sign",
                                  "Negative sign",
                                  "Release command keys",
                                  "Transfer command",
                                  "Release number keys",
                                  "Transfer number",
                                  "Mains on",
                                  "Mains off",
                                  "Heaters on",
                                  "Heaters off",
                                  "Anode on",
                                  "Anode off",
                                  "Inhibit drum writes",
                                  "Erase drum (left)",
                                  "Stop on magnetic access",
                                  "Inhibit magnetic writes",
                                  "Stop on punched access",
                                  "Initial start (Shift+F5)",
                                  "Initial reset (Ctrl+R)",
                                  "Stop (F6)",
                                  "Run (F5)",
                                  "Single step (F7)",
                                  "Clear command to skip",
                                  "Repeat",
                                  "Hold command register",
                                  "Enable address stop"};
    static const char *other[] = {"Block overflow",     "Clear overflow memory", "Stop on overflow",
                                  "Erase drum (right)", "List commands",         "Trace results",
                                  "Decimal panel",      "Print accumulator"};
    char v[16];
    if (id < 0) {
        buf[0] = 0;
        return;
    }
    if (id < SIGN_PLUS) {
        octal(v, entry(id >= 48), id >= 48 ? 12 : 6);
        sprintf(buf, "%s %s  /  digit %d", id < 48 ? "Command" : "Number", v, id % 8);
    } else if (id < ADDRESS)
        strcpy(buf, names[id - SIGN_PLUS]);
    else if (id < BLOCK_PHI)
        sprintf(buf, "Stop address %04o  /  bit %d", m->stop_address, id - ADDRESS + 1);
    else if (id < TRANSFER)
        strcpy(buf, other[id - BLOCK_PHI]);
    else if (id < INSPECT)
        sprintf(buf, "Transfer switch %d  /  %03o", id - TRANSFER + 1, m->keys);
    else if (id < DIAL1) {
        octal(v, ural1_control(m), 12);
        sprintf(buf, "Drum %04o = %s  /  bit %d", m->control_address, v, id - INSPECT + 1);
    } else if (id <= DIAL2) {
        int pos = p->selector[0];
        sprintf(buf, "Selector %d at %d  /  %d V", id - DIAL1 + 1, p->selector[id - DIAL1] + 1,
                p->volts);
        if (pos >= 9)
            sprintf(buf + strlen(buf), "  /  rectifier %d", (pos - 9) * 12 + p->selector[1] + 1);
    } else
        strcpy(buf, id == WATCH ? "Stopwatch start / stop / reset" : "Reset stopwatch");
    if (id <= SIGN_MINUS || (id >= POWER && id < DRUM_LOCK && !(id & 1)) ||
        (id >= DRUM_LOCK && id < INITIAL) ||
        (id >= REPEAT_KEY && id < DIAL1 && id != CLEAR_PHI && id != PRINT_SUM))
        strcat(buf, p->key[id] ? "  [on]" : "  [off]");
    if (blocked(id)) {
        strcat(buf, "  /  ");
        strcat(buf, blocked(id));
    }
}
static void lamp_reading(int id, char *buf, int copy)
{
    static const char *modes[] = {"Magnetic recording or playback",
                                  "Punched tape input",
                                  "Result printing",
                                  "Perforation",
                                  "Program listing I",
                                  "Program listing II",
                                  "Repeat",
                                  "Stopped",
                                  "Power fault (unmodelled)",
                                  "Magnetic access stop",
                                  "Punched access stop",
                                  "Service control (unmodelled)",
                                  "Command reset inhibited",
                                  "Drum writes inhibited",
                                  "Magnetic writes inhibited",
                                  "Overflow blocked"};
    const char *name;
    int bit, digits;
    uint64_t value;
    char v[16];
    if (id >= PHI) {
        name = id == PHI ? "Arithmetic phi" : id == OMEGA ? "Omega" : modes[id - MODES];
        sprintf(buf, "%s  /  %s", name, p->lamp[id] ? "lit" : "dark");
        return;
    }
    if (id < REG) {
        name = "Accumulator";
        value = m->s;
        bit = id - SUM;
        digits = 13;
    } else if (id < CONTROL) {
        name = "Arithmetic register";
        value = m->r;
        bit = id - REG;
        digits = 12;
    } else if (id < OP) {
        name = "Control register";
        value = ural1_control(m);
        bit = id - CONTROL;
        digits = 12;
    } else if (id < PC) {
        name = "Operation";
        value = m->decoder;
        bit = id - OP;
        digits = 2;
    } else if (id < COMMAND) {
        name = "Command counter";
        value = m->pc;
        bit = id - PC;
        digits = 4;
    } else {
        name = "Command register";
        value = m->command;
        bit = id - COMMAND;
        digits = 6;
    }
    octal(v, value, digits);
    if (copy) {
        strcpy(buf, v);
        return;
    }
    sprintf(buf, "%s  /  bit %d = %d  /  %s octal%s", name, bit + 1, (int)((value >> bit) & 1), v,
            run.power < 4 ? "  (power off)" : "");
}

void lamp_hint(int id, char *buf) { lamp_reading(id, buf, 0); }
void lamp_value(int id, char *buf) { lamp_reading(id, buf, 1); }
