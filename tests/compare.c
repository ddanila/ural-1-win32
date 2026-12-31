/* Write fields explicitly so object layout, enum sizes and padding cannot
   conceal differences between the host and the Watcom executable. */
#include "ural1.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static struct ural1 m;
static struct ural1_zone zones[12], mag[4];
static char input[30000];
static FILE *out;
static void field(uint64_t v)
{
    uint32_t halves[2];
    halves[0] = (uint32_t)v;
    halves[1] = (uint32_t)(v >> 32);
    if (fwrite(halves, sizeof halves, 1, out) != 1)
        exit(2);
}
static int run(const char *name, int resume, int movie)
{
    unsigned n, i;
    FILE *f = fopen(name, "rb");
    if (!f)
        return 1;
    n = fread(input, 1, sizeof input - 1, f);
    input[n] = 0;
    fclose(f);
    memset(&m, 0, sizeof m);
    m.punched.zones = zones;
    m.punched.capacity = 12;
    m.magnetic.zones = mag;
    m.magnetic.capacity = 4;
    m.magnetic.writable = 1;
    if (!ural1_parse_tape(&m.punched, input, 0))
        return 1;
    ural1_initial_start(&m);
    for (n = 0; n < 20000; n++) {
        struct ural1_lamps l = {0};
        struct ural1_event e = ural1_tact_lamps(&m, NULL, &l);
        field(m.pc);
        field(m.command);
        field(m.s);
        field(m.r);
        field(m.extra);
        field(m.f);
        field(m.decoder);
        field(m.omega);
        field(m.phi);
        field(m.phi_latch);
        field(m.stop);
        field(m.elapsed);
        field(m.progress);
        field(m.device);
        field(e.output);
        field(e.value);
        field(e.writes);
        field(e.first);
        field(e.committed);
        field(e.done);
        for (i = 0; i < e.writes; i++)
            field(m.drum[(e.first + i) & 03777]);
        field(l.total);
        field(l.omega);
        field(l.phi);
        for (i = 0; i < 37; i++)
            field(l.s[i]);
        for (i = 0; i < 36; i++)
            field(l.r[i]);
        for (i = 0; i < 18; i++)
            field(l.command[i]);
        for (i = 0; i < 11; i++)
            field(l.counter[i]);
        for (i = 0; i < 5; i++)
            field(l.decoder[i]);
        if (m.stop) {
            if (resume && m.stop == URAL1_HALT) {
                resume = 0;
                ural1_resume(&m);
            } else
                break;
        }
        if (movie && n >= 1999)
            break;
    }
    printf("%s %u tacts, PC %04o\n", name, n + 1, m.pc);
    return (!movie && m.stop != URAL1_HALT) || n == 20000;
}
int main(int argc, char **argv)
{
    if (argc != 2 || !(out = fopen(argv[1], "wb")))
        return 1;
    /* Identify the field layout of this little-endian trace. */
    if (fwrite("URAL1-v1", 1, 8, out) != 8)
        return 1;
    if (run("decks/visitor.upt", 0, 0) || run("decks/guide-add.upt", 1, 0) ||
        run("decks/guide-loop.upt", 1, 0) || run("decks/roundtrip.upt", 0, 0) ||
        run("decks/film.upt", 0, 1))
        return 1;
    return fclose(out) != 0;
}
