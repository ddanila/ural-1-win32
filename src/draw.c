#include "console.h"
#include <string.h>

/* Coordinates are in units of 1/1800 of the full drawing width. */
static HDC dc;
static int scale, dx, dy;
static HBRUSH lit, ink, paper, glass;
static const ConsoleState *display_state;
RECT hits[CONTROLS], lenses[LAMPS];
static HPEN quiet, normal_pen;
static POINT lamps[LAMPS], centers[CONTROLS + LAMPS];
static HBRUSH shades[3], rim;
static int guide_detail, framed; /* Control or lamp index plus one, zero for full drawing. */
static const RECT *detail_clip;
static int px(int n);
static void hit(int id, int x, int y, int rx, int ry)
{
    centers[id].x = x;
    centers[id].y = y + (id >= WATCH ? 0 : 514);
    SetRect(hits + id, dx + px(x - rx), dy + px(y - ry), dx + px(x + rx) + 1, dy + px(y + ry) + 1);
}
static HBRUSH light(int id)
{
    int b = display_state->lamp[id];
    return !b ? glass : b < 40 ? shades[0] : b < 120 ? shades[1] : b < 210 ? shades[2] : lit;
}
static int px(int n) { return (n * scale + WIDTH / 2) / WIDTH; }
static int X(int n) { return dx + px(n); }
static int Y(int n) { return dy + px(n); }
static void line(int x, int y, int u, int v)
{
    MoveToEx(dc, X(x), Y(y), NULL);
    LineTo(dc, X(u), Y(v));
}
static void box(int x, int y, int w, int h, int radius)
{
    RoundRect(dc, X(x), Y(y), X(x + w) + 1, Y(y + h) + 1, px(radius * 2), px(radius * 2));
}
static void disk(int x, int y, int r, HBRUSH fill)
{
    HGDIOBJ old = SelectObject(dc, fill);
    Ellipse(dc, X(x - r), Y(y - r), X(x + r) + 1, Y(y + r) + 1);
    SelectObject(dc, old);
}
static void ring(int x, int y, int r) { disk(x, y, r, paper); }
static void polygon(int x, int y, const int *p, int n)
{
    POINT a[16];
    int i;
    for (i = 0; i < n; i++) {
        a[i].x = X(x + p[i * 2]);
        a[i].y = Y(y + p[i * 2 + 1]);
    }
    Polygon(dc, a, n);
}

/* Each caption uses the largest strike that fits both axes. Preserve the
   requested tracking of the widely spaced headings at every scale. */
typedef struct {
    unsigned code;
    BYTE tiny[5], condensed[7], narrow[7], wide[7];
    const char *path;
} Letter;
#include "../build/lettering.h"
static const Letter *letter(unsigned code)
{
    unsigned i;
    for (i = 0; i < sizeof alphabet / sizeof *alphabet; i++)
        if (code == alphabet[i].code)
            return alphabet + i;
    return NULL;
}
static void strike(const Letter *g, int left, int top, int width, int height)
{
    const BYTE *rows = width == 5    ? g->wide
                       : width == 4  ? g->narrow
                       : height == 7 ? g->condensed
                                     : g->tiny;
    int row;
    for (row = 0; row < height; row++) {
        int i = 0;
        int mask = rows[row];
        while (i < width) {
            if (mask & (1 << (width - 1 - i))) {
                MoveToEx(dc, left + i, top + row, NULL);
                do {
                    i++;
                } while (i < width && (mask & (1 << (width - 1 - i))));
                LineTo(dc, left + i, top + row);
            } else
                i++;
        }
    }
}
static void stroke(const char *p, int left, int top, int width, int height)
{
    while (*p) {
        POINT v[20];
        int count = 0;
        while (*p && *p != ' ') {
            v[count].x = left + ((*p++ - '0') * (width - 1) + 3) / 6;
            v[count++].y = top + ((*p++ - '0') * (height - 1) + 4) / 8;
        }
        /* GDI omits the last pixel of an open polyline. */
        Polyline(dc, v, count);
        MoveToEx(dc, v[count - 1].x, v[count - 1].y, NULL);
        LineTo(dc, v[count - 1].x + 1, v[count - 1].y);
        if (*p)
            p++;
    }
}
static unsigned readchar(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p++;
    if (c >= 224) {
        c = ((c & 15) << 6) | (*p++ & 63);
        c = (c << 6) | (*p++ & 63);
    } else if (c >= 192)
        c = ((c & 31) << 6) | (*p++ & 63);
    *s = (const char *)p;
    return c;
}
#ifndef CHECK_LABEL
#define CHECK_LABEL(x, y, w, h, s) ((void)0)
#endif
static void label(int x, int y, int h, int pitch, const char *s)
{
    const char *q = s;
    int n = 0, i, ht = px(h), step = px(pitch), width, height, left, top, vector;
    while (*q) {
        readchar(&q);
        n++;
    }
    if (!n || (guide_detail && n > 3))
        return;
    if (step < 4 && n > 2 && !(n == 3 && scale >= 850))
        return;
    if (n >= 8 && pitch <= 9)
        step = (pitch * scale + (pitch == 9 && n <= 10 ? 400 : 0)) / WIDTH;

    step = max(step, 4);
    vector = ht >= 11 && step >= 8;
    if (vector) {
        height = ht;
        width = min((ht * 3 + 2) / 4, step - max(2, px(2)));
    } else {
        width = ht < 6 || step == 4 ? 3 : step == 5 ? 4 : 5;
        height = ht < 6 ? 5 : 7;
    }
    left = X(x) - ((n - 1) * step + width) / 2;
    top = Y(y) + (ht - height) / 2;
    if (detail_clip && (top > detail_clip->bottom + 4 || top + height + 4 < detail_clip->top ||
                        left > detail_clip->right + 4 || left + n * step + 4 < detail_clip->left))
        return;
    if (framed && (left < detail_clip->left + 1 || top < detail_clip->top + 1 ||
                   left + (n - 1) * step + width >= detail_clip->right ||
                   top + height >= detail_clip->bottom))
        return;
    CHECK_LABEL(left, top, (n - 1) * step + width, height, s);
    for (i = 0; i < n; i++) {
        const Letter *g = letter(readchar(&s));
        if (!g)
            continue;
        if (vector) {
            int w = width;
            if (width % 2 == 0 && width > 4 && strchr("IT1+", (int)g->code) && g->code < 128)
                w--;
            stroke(g->path, left + i * step, top, w, height);
        } else
            strike(g, left + i * step, top, width, height);
    }
}
static void text(int x, int y, const char *s) { label(x, y, 12, 9, s); }
static void number(int x, int y, int n)
{
    char b[5];
    wsprintfA(b, "%d", n);
    label(x, y, 11, n < 10 ? 10 : 9, b);
}
/* Sine in thousandths for each minute on the dial. */
static int sine(int i)
{
    static const int q[] = {0,   105, 208, 309, 407, 500, 588, 669,
                            743, 809, 866, 914, 951, 978, 995, 1000};
    i = (i + 120) % 60;
    return (i >= 30 ? -1 : 1) * q[(i % 30) > 15 ? 30 - i % 30 : i % 30];
}
static int sx(int i, int r) { return sine(i) * r / 1000; }
static int sy(int i, int r) { return -sx(i + 15, r); }
static void spoke(int x, int y, int i, int a, int b)
{
    line(x + sx(i, a), y + sy(i, a), x + sx(i, b), y + sy(i, b));
}
static void clock_face(int x, int y)
{
    int i;
    ring(x, y, 67);
    for (i = -1; i <= 1; i += 2) {
        ring(x + 57 * i, y + 27, 13);
        ring(x + 57 * i, y + 27, 7);
        if (scale >= 1300)
            line(x + 57 * i - 4, y + 31, x + 57 * i + 4, y + 23);
    }
    ring(x, y, 57);
    if (scale >= 1300)
        ring(x, y, 53);
    ring(x, y, 49);
    if (scale >= 2200) {
        ring(x, y, 60);
        for (i = 0; i < 60; i += 5)
            disk(x + sx(i, 45), y + sy(i, 45), 1, ink);
    }
    for (i = 0; i < 60; i++) {
        if (scale >= 1350 || i % 5 == 0)
            spoke(x, y, i, 48, i % 5 ? 46 : 42);
        if (i % 5 == 0 && i != 30 && (scale >= 980 || i % 15 == 0)) {
            char num[4];
            wsprintfA(num, "%d", i ? i / 5 : 12);
            label(x + sx(i, 36), y + sy(i, 36) - 5, 10, 8, num);
        }
    }
    ring(x, y + 27, 14);
    if (scale >= WIDTH)
        ring(x, y + 27, 12);
    for (i = 0; i < 60; i += 5)
        spoke(x, y + 27, i, 10, 13);
    spoke(x, y, display_state->second, -11, 45);
    spoke(x, y + 27, display_state->watch, -3, 10);
    if (scale >= 1800) {
        ring(x, y + 27, 8);
        spoke(x, y + 27, display_state->watch, -3, 10);
    }
    if (scale >= 1350)
        disk(x, y + 27, 2, ink);
    hit(WATCH, x + 57, y + 27, 15, 15);
    hit(WATCH_RESET, x - 57, y + 27, 15, 15);
    for (i = 0; i < 2; i++) {
        int pos = i ? display_state->minute : display_state->hour * 5 + display_state->minute / 12;
        int len = i ? 36 : 24;
        int half = i ? 3 : 5;
        int hand[8];
        hand[0] = sx(pos, -7);
        hand[1] = sy(pos, -7);
        hand[2] = sx(pos + 15, half) + sx(pos, len / 2);
        hand[3] = sy(pos + 15, half) + sy(pos, len / 2);
        hand[4] = sx(pos, len);
        hand[5] = sy(pos, len);
        hand[6] = sx(pos - 15, half) + sx(pos, len / 2);
        hand[7] = sy(pos - 15, half) + sy(pos, len / 2);
        SelectObject(dc, ink);
        polygon(x, y, hand, 4);
        SelectObject(dc, paper);
    }
    disk(x, y, 5, ink);
    if (scale >= WIDTH)
        ring(x, y, 2);
}
static void socket_outline(int x, int y)
{
    static const int nut[] = {-16, 0, -8, -14, 8, -14, 16, 0, 8, 14, -8, 14};
    polygon(x, y, nut, 6);
}
static void lens_face(int x, int y, int id)
{
    HBRUSH tint = light(id);
    disk(x, y, 11, scale >= 980 && tint == lit ? rim : tint);
    if (scale >= 900) {
        HGDIOBJ old = SelectObject(dc, GetStockObject(NULL_PEN));
        if (scale >= 980 && tint == lit) {
            disk(x, y - 1, 9, lit);
            disk(x - 2, y - 3, 5, shades[1]);
            disk(x, y, 3, lit);
        }
        if (scale >= 1450) {
            disk(x + 3, y + 6, 2, tint == lit ? shades[2] : glass);
            disk(x - 5, y - 3, 3, GetStockObject(WHITE_BRUSH));
        }
        disk(x - 4, y - 4, 2, paper);
        if (scale >= 1750)
            disk(x - 1, y - 6, 1, paper);
        SelectObject(dc, old);
    }
}
static void lamp(int x, int y, int id)
{
    centers[CONTROLS + id].x = x;
    centers[CONTROLS + id].y = y;
    SetRect(lenses + id, X(x - 15), Y(y - 14), X(x + 15) + 1, Y(y + 14) + 1);
    if (scale >= 1400)
        SelectObject(dc, ink);
    socket_outline(x, y);
    SelectObject(dc, paper);
    if (scale >= 1400)
        ring(x, y, 13);
    if (scale >= 2100) {
        line(x - 7, y - 12, x - 2, y - 12);
        line(x + 2, y + 12, x + 7, y + 12);
    }
    lamps[id].x = x;
    lamps[id].y = y;
    lens_face(x, y, id);
}
static void bank(int x, int y, int id, int count)
{
    int bit;
    for (bit = 0; bit < count; bit++) {
        int a = x - 35 * bit - 13 * (bit / 3);
        if (id == REG && bit == 35)
            a = 200;
        if (framed && (X(a - 15) < detail_clip->left || X(a + 15) >= detail_clip->right))
            continue;
        lamp(a, y, id + bit);
        if ((id == SUM && bit == 36) || (id == REG && bit == 35))
            text(a, y + 20, "ЗНАК");
        else if (id != COMMAND || bit != 17)
            number(a, y + 20, bit + 1);
    }
}
/* Smolnikov (1961), foldout II.7, M329. */
static void panel(void)
{
    static const int pos[] = {198,  288,  369,  450,  531,  612,  693,  774,
                              1020, 1106, 1192, 1278, 1364, 1450, 1536, 1622};
    static const char *names[][3] = {{"ЗАПИСЬ", "ВОСПРОИЗВЕ-", "ДЕНИЯ С НМЛ"},
                                     {"СЧИТЫВАНИЕ", "С НПЛ"},
                                     {"ПЕЧАТЬ", "РЕЗУЛЬТАТОВ"},
                                     {"ПЕРФОРИ-", "РОВАНИЕ"},
                                     {"I ПЕЧАТЬ", "ПРОГРАММЫ"},
                                     {"II ПЕЧАТЬ", "ПРОГРАММЫ"},
                                     {"МНОГОКРАТ-", "НАЯ ВЫДАЧА"},
                                     {"ОСТАНОВКА"},
                                     {"НЕИСПРАВ-", "НОСТЬ", "ПИТАНИЯ"},
                                     {"ОБРАЩЕНИЕ", "К НМЛ"},
                                     {"ОБРАЩЕНИЕ", "К НПЛ"},
                                     {"ПРОФ-", "КОНТРОЛЬ"},
                                     {"БЛОКИРОВКА", "СБРОСА РГ", "КОМАНД"},
                                     {"БЛОКИРОВКА", "ЗАПИСИ НМБ"},
                                     {"БЛОКИРОВКА", "ЗАПИСИ НМЛ"},
                                     {"БЛОКИРОВ-", "КА φ"}};
    int i, j;
    if (!framed) {
        box(105, 20, 1590, 504, 1);
        ring(119, 74, 8);
        ring(1681, 74, 8);
        box(132, 38, 1536, 468, 32);
        box(140, 46, 1520, 452, 26);
    }
    label(900, 54, 17, 131, "СУММАТОР");
    bank(1605, 91, SUM, 37);
    label(875, 130, 16, 40, "РЕГИСТР АРИФМЕТИЧЕСКОГО УСТРОЙСТВА");
    bank(1605, 168, REG, 36);
    label(900, 205, 16, 36, "КОНТРОЛЬНЫЙ РЕГИСТР");
    bank(1605, 245, CONTROL, 36);
    label(268, 291, 15, 11, "НОМЕР ОПЕРАЦИИ");
    bank(349, 330, OP, 5);
    label(590, 291, 16, 23, "СЧЕТЧИК КОМАНД");
    bank(788, 330, PC, 11);
    label(1295, 291, 16, 43, "РЕГИСТР КОМАНД");
    bank(1625, 330, COMMAND, 18);
    lamp(866, 293, PHI);
    lamp(910, 293, OMEGA);
    label(866, 313, 14, 12, "φ");
    label(910, 313, 14, 12, "ω");
    if (!framed)
        clock_face(888, 401);
    label(492, 378, 14, 38, "РЕЖИМЫ РАБОТЫ");
    label(1110, 378, 13, 12, "ПРИЧИНЫ ОСТАНОВКИ");
    label(1440, 378, 14, 24, "НЕ ВЫКЛЮЧЕНО");
    for (i = 0; i < 16; i++) {
        if (framed && (X(pos[i] - 16) < detail_clip->left || X(pos[i] + 16) >= detail_clip->right))
            continue;
        lamp(pos[i], 414, MODES + i);
        for (j = 0; j < 3 && names[i][j]; j++)
            label(pos[i], 435 + 18 * j, 12,
                  (i >= 4 && i <= 7) || i == 15 || strlen(names[i][j]) > 18 ? 8 : 9, names[i][j]);
    }
}
static void toggle(int x, int y, int id)
{
    int d = display_state->key[id] ? -1 : 1;
    int tip = display_state->pressed == id ? 9 : 18;
    int lever[] = {-3, 0, -5, 0, 5, 0, 3, 0};
    if (framed && (Y(y - 14) < detail_clip->top || Y(y + 14) >= detail_clip->bottom))
        return;
    hit(id, x, y, 16, 19);
    SelectObject(dc, display_state->disabled[id] ? quiet : normal_pen);
    socket_outline(x, y);
    if (scale >= 900)
        ring(x, y, 13);
    lever[3] = lever[5] = tip * d;
    SelectObject(dc, display_state->key[id] ? ink : paper);
    polygon(x, y, lever, 4);
    if (scale >= 1550 && display_state->key[id]) {
        HGDIOBJ old = SelectObject(dc, GetStockObject(WHITE_PEN));
        line(x - 2, y + d * 5, x - 3, y + d * (tip - 3));
        SelectObject(dc, old);
    }
    if (scale >= 1800 && tip == 18) {
        line(x - 4, y + 11 * d, x + 4, y + 11 * d);
        line(x - 4, y + 13 * d, x + 4, y + 13 * d);
    }
    if (scale >= 1450 && !display_state->key[id])
        line(x + 2, y + d * 6, x + 3, y + d * (tip - 3));
    SelectObject(dc, paper);
    disk(x, y + tip * d, 5,
         display_state->pressed == id ? lit
         : display_state->key[id]     ? ink
                                      : paper);
    if (scale >= 1550)
        disk(x, y + tip * d, 2, paper);
    ring(x, y, 5);
    if (scale >= 1500)
        disk(x, y, 2, ink);
    SelectObject(dc, normal_pen);
}
static void button(int x, int y, int id)
{
    int pushed = display_state->pressed == id;
    int latch = display_state->key[id] && id >= DRUM_LOCK;
    int radius = id >= POWER && id < DRUM_LOCK ? 21 : 17;
    if (framed && (Y(y - radius) < detail_clip->top || Y(y + radius) >= detail_clip->bottom))
        return;
    hit(id, x, y, radius + 2, radius + 2);
    SelectObject(dc, display_state->disabled[id] ? quiet : normal_pen);
    disk(x, y, radius, pushed ? ink : paper);
    if (!pushed && scale >= 1100)
        ring(x, y, radius - 3);
    disk(x, y + (pushed ? 2 : -1), pushed ? 10 : 12, pushed ? shades[1] : latch ? lit : paper);
    if (scale >= 1300 && !pushed) {
        line(x - 6, y + 10, x + 6, y + 10);
        line(x - 5, y + 11, x + 5, y + 11);
    }
    if (scale >= 1700 && !pushed) {
        line(x - 9, y - 7, x - 5, y - 10);
        line(x - 5, y - 10, x + 1, y - 11);
    }
    if (pushed || latch)
        line(x - 6, y + 6, x + 6, y + 6);
    SelectObject(dc, normal_pen);
}
/* M330. The needle and the tick marks use the same angular interpolation.
   A full sweep spans ten minute divisions of the clock. */
static void gauge_point(int v, int radius, int *x, int *y)
{
    int pos = v / 30 - 5, rem = v % 30;
    *x = 185 + (sx(pos, radius) * (30 - rem) + sx(pos + 1, radius) * rem) / 30;
    *y = 250 + (sy(pos, radius) * (30 - rem) + sy(pos + 1, radius) * rem) / 30;
}
static void screw(int x, int y, int r)
{
    ring(x, y, r);
    if (scale >= 900)
        line(x - r + 1, y + r - 1, x + r - 1, y - r + 1);
}
static void meter(void)
{
    int i, tx, ty;
    box(101, 107, 169, 138, 10);
    for (i = 0; i < 4; i++)
        screw(112 + 146 * (i % 2), 118 + 116 * (i / 2), 4);
    /* Curved top and cut-out around the pivot. */
    for (i = 0; i <= 300; i += 10) {
        int x, y;
        gauge_point(i, 112, &x, &y);
        if (i)
            line(tx, ty, x, y);
        tx = x;
        ty = y;
        if (scale >= 1300 || i % 50 == 0) {
            int u, v;
            gauge_point(i, i % 50 ? 116 : 120, &u, &v);
            line(x, y, u, v);
        }
    }
    for (i = -5; i < 5; i++)
        line(185 + sx(i, 136), 250 + sy(i, 136), 185 + sx(i + 1, 136), 250 + sy(i + 1, 136));
    line(117, 133, 117, 192);
    line(253, 133, 253, 192);
    line(117, 192, 148, 192);
    line(222, 192, 253, 192);
    for (i = -4; i < 4; i++)
        line(185 + sx(i, 90), 266 + sy(i, 81), 185 + sx(i + 1, 90), 266 + sy(i + 1, 81));
    for (i = 0; i <= 300; i += 50) {
        int x, y;
        if (scale < 1450 && i % 150)
            continue;
        if (scale < 780 && i == 150)
            continue;
        gauge_point(i, 126, &x, &y);
        label(i == 0 ? 124 : 185 + (x - 185) * 92 / 100, y - 5, 9, scale < 1450 ? 8 : 6,
              i == 0     ? "0"
              : i == 50  ? "50"
              : i == 100 ? "100"
              : i == 150 ? "150"
              : i == 200 ? "200"
              : i == 250 ? "250"
                         : "300");
    }
    label(185, 153, 15, 12, "V");
    gauge_point(display_state->volts, 111, &tx, &ty);
    line(185 + (tx - 185) * 65 / (250 - ty), 185, tx, ty);
    if (scale >= 1800) {
        for (i = 5; i < 300; i += 10) {
            int x, y, u, v;
            gauge_point(i, 112, &x, &y);
            gauge_point(i, 109, &u, &v);
            line(x, y, u, v);
        }
    }
    disk(185, 213, 8, ink);
    if (scale >= 850) {
        HPEN pen = SelectObject(dc, GetStockObject(WHITE_PEN));
        line(182, 218, 188, 208);
        SelectObject(dc, pen);
    }
    label(185, 249, 11, 8, "КОНТРОЛЬ НАПРЯЖЕНИЙ");
}
static void supply(void)
{
    int i, j;
    static const char *s[] = {"СЕТЬ", "НАКАЛ-СМЕЩЕНИЕ", "АНОД"};
    if (!framed)
        meter();
    if (!framed || framed - 1 >= DIAL1)
        for (i = 0; i < 2; i++) {
            int x = 117 + i * 130;
            hit(DIAL1 + i, x, 310, 36, 36);
            ring(x, 310, 28);
            ring(x, 310, 21);
            if (scale >= 1200)
                for (j = 0; j < 60; j += 5)
                    spoke(x, 310, j, 18, 21);
            ring(x, 310, 8);
            for (j = 0; j < 12; j++) {
                int k = 5 * j + 2;
                spoke(x, 310, k, 29, 35);
                if (scale >= 700 || j % 3 == 0)
                    number(x + sx(k, 46), 304 + sy(k, 42), j + 1);
            }
            j = display_state->selector[i] * 5 + 2;
            spoke(x, 310, j, 7, 28);
            disk(x + sx(j, 16), 310 + sy(j, 16), 5,
                 display_state->pressed == DIAL1 + i ? lit : ink);
            if (scale >= 1250) {
                spoke(x, 310, j - 1, 18, 26);
                spoke(x, 310, j + 1, 18, 26);
                disk(x, 310, 4, paper);
            }
        }
    for (i = 0; i < 3; i++) {
        int x = 94 + 86 * i;
        if (framed && framed - 1 >= DIAL1)
            break;
        disk(x, 364, 5, display_state->key[POWER + i * 2] ? lit : paper);
        label(x, 374, 12, 9, "ВКЛЮЧЕНО");
        button(x, 406, POWER + i * 2);
        label(x, 429, 11, 7, s[i]);
        button(x, 463, POWER + i * 2 + 1);
        label(x, 487, 12, 8, "ВЫКЛЮЧЕНО");
    }
}
/* The script and monogram share DAC's 1640 x 720 plate coordinate system.
   Scale directly into device pixels so small counters stay open at high zoom. */
#include "../build/plate.h"
#define LENGTH(x) (sizeof(x) / sizeof((x)[0]))
static void engraving(const short path[][2], int count, const int sizes[], int parts)
{
    POINT points[LENGTH(script)];
    HGDIOBJ pen = SelectObject(dc, GetStockObject(NULL_PEN));
    HGDIOBJ brush = SelectObject(dc, ink);
    int i;
    for (i = 0; i < count; i++) {
        if (path == script) {
            points[i].x = X(910) + (path[i][0] - 820) * px(104) / 933;
            points[i].y = Y(118) + (path[i][1] - 300) * px(25) / 312;
        } else {
            points[i].x = X(910) + (path[i][0] - 820) * px(40) / 270;
            points[i].y = Y(144) + (path[i][1] - 587) * px(16) / 124;
        }
    }
    PolyPolygon(dc, points, sizes, parts);
    SelectObject(dc, brush);
    SelectObject(dc, pen);
}
static void plate(void)
{
    static const int star[] = {0, -6, 2, -2, 7, -2, 3, 1, 4, 6, 0, 3, -4, 6, -3, 1, -7, -2, -2, -2};
    int i;
    box(787, 68, 246, 94, 7);
    if (scale >= 1550)
        box(790, 71, 240, 88, 5);
    for (i = 0; i < 4; i++)
        screw(794 + 232 * (i % 2), 75 + 80 * (i / 2), 3);
    if (scale >= 1700) {
        line(802, 79, 842, 79);
        line(990, 79, 1017, 79);
        line(804, 115, 1015, 115);
        line(794, 84, 1026, 84);
        line(859, 144, 859, 155);
        line(960, 144, 960, 155);
    }
    text(869, 73, "СССР");
    polygon(910, 78, star, 10);
    text(957, 73, "МП И СА");
    label(910, 88, 10, 8, "УНИВЕРСАЛЬНАЯ АВТОМАТИЧЕСКАЯ");
    label(910, 101, 10, 8, "ЦИФРОВАЯ ВЫЧИСЛИТЕЛЬНАЯ МАШИНА");
    for (i = 0; i < 3; i++) {
        line(812 + 5 * i, 133 - 6 * i, 847, 133 - 6 * i);
        line(970, 133 - 6 * i, 1005 + 5 * i, 133 - 6 * i);
    }
    engraving(script, LENGTH(script), script_sizes, LENGTH(script_sizes));

    box(806, 141, 46, 17, 1);
    box(967, 141, 49, 17, 1);
    text(829, 143, "1957");
    if (scale >= 1550)
        engraving(monogram, LENGTH(monogram), monogram_sizes, LENGTH(monogram_sizes));
    else
        text(910, 144, "САМ");
    text(992, 143, "№ 009");
}
static void keyboard(void)
{
    int i, j;
    if (framed)
        box(framed - 1 < 48 || framed - 1 == CLEAR_LEFT || framed - 1 == ENTER_LEFT ? 565 : 800,
            181,
            framed - 1 < 48 || framed - 1 == CLEAR_LEFT || framed - 1 == ENTER_LEFT ? 227 : 455,
            174, 10);
    else
        box(565, 181, 690, 174, 10);
    for (i = 0; i < 18; i++) {
        int x = 612 + 31 * i + 6 * (i / 3) + (i >= 6 ? 39 : 0);
        for (j = 0; j < 8; j++) {
            int y = 197 + 20 * j;
            int key = DIGIT + 8 * i + 7 - j;
            hit(key, x, y, 14, 9);
            SelectObject(dc, display_state->disabled[key] ? quiet : normal_pen);
            if (display_state->pressed == key)
                y++;
            disk(x, y,
                 display_state->pressed == key ? 7
                 : scale < 1350                ? 8
                                               : 9,
                 display_state->pressed == key ? shades[1]
                 : display_state->key[key]     ? lit
                                               : paper);
            if (display_state->key[key] || display_state->pressed == key) {
                line(x - 5, y + 7, x + 5, y + 7);
                if (scale < 1400)
                    line(x - 5, y + 8, x + 5, y + 8);
            }
            if (scale >= 1600 && display_state->pressed == key)
                ring(x, y - 1, 9);
            if (scale >= 1750 && !display_state->key[key] && display_state->pressed != key)
                ring(x, y - 1, 7);
            {
                char numeral[2];
                numeral[0] = '7' - j;
                numeral[1] = 0;
                label(x, y - 5, scale < 1180 ? 9 : 10, scale >= 1500 ? 9 : 8, numeral);
            }
            SelectObject(dc, normal_pen);
        }
    }
    for (i = 0; i < 3; i++) {
        int x = i == 0 ? 580 : i == 1 ? 813 : 1240;
        int id = i == 0 ? CLEAR_LEFT : i == 1 ? SIGN_PLUS : CLEAR_RIGHT;
        for (j = 0; j < 2; j++) {
            int y = 272 + j * 61;
            hit(id + j, x, y, 12, 16);
            SelectObject(dc, display_state->disabled[id + j] ? quiet : normal_pen);
            SelectObject(dc, display_state->pressed == id + j ? shades[1]
                             : display_state->key[id + j]     ? lit
                                                              : paper);
            box(x - 11, y - 15, 22, 30, 9);
            SelectObject(dc, paper);
            text(x, y - 5, i == 1 ? (j ? "-" : "+") : (j ? "И" : "ВЗ"));
            SelectObject(dc, normal_pen);
        }
    }
}
static void caption(int x, int y, const char *a, const char *b)
{
    text(x, y, a);
    text(x, y + 16, b);
}
static void transport(void)
{
    static const int x[] = {639, 725, 829, 906, 989, 1085, 1168, 1254};
    static const char *a[][2] = {{"НАЧАЛЬНЫЙ", "ПУСК"},
                                 {"НАЧАЛЬНЫЙ", "СБРОС"},
                                 {"", "ОСТАНОВКА"},
                                 {"", "ПУСК"},
                                 {"ОДНОТАКТНЫЙ", "РЕЖИМ"},
                                 {"ПРОПУСК", "ТАКТА"},
                                 {"МНОГОКРАТ-", "НАЯ ВЫДАЧА"},
                                 {"СБРОСА", NULL}};
    int i;
    label(425, 227, 15, 11, "МАГНИТНЫЙ БАРАБАН");
    caption(378, 254, "БЛОКИРОВКА", "ЗАПИСИ");
    text(479, 270, "СТИРАНИЕ");
    toggle(390, 304, DRUM_LOCK);
    button(474, 304, ERASE_LEFT);
    label(398, 372, 14, 10, "МАГНИТНАЯ ЛЕНТА");
    label(553, 374, 14, 10, "ПЕРФОЛЕНТА");
    caption(349, 392, "ОСТАНОВКА", "ПРИ ОБРА-");
    text(349, 424, "ЩЕНИИ");
    label(448, 400, 12, 9, "БЛОКИРОВКА");
    text(448, 416, "ЗАПИСИ");
    caption(540, 392, "ОСТАНОВКА", "ПРИ ОБРА-");
    text(540, 424, "ЩЕНИИ");
    toggle(349, 453, MAG_STOP);
    toggle(448, 453, MAG_LOCK);
    toggle(540, 453, TAPE_STOP);
    label(1254, 374, 12, 8, "БЛОКИРОВКА");
    for (i = 0; i < 8; i++) {
        label(x[i], i == 7 ? 390 : 404, 12, i == 4 || i == 6 ? 8 : 9, a[i][0]);
        if (i == 7) {
            label(x[i], 406, 11, 8, "РЕГИСТРА");
            label(x[i], 422, 11, 8, "КОМАНД");
        } else
            label(x[i], 420, 12, i == 6 ? 8 : 9, a[i][1]);
        if (i < 6)
            button(x[i], 453, INITIAL + i);
        else
            toggle(x[i], 453, INITIAL + i);
    }
}
static void right_side(void)
{
    int i;
    label(1525, 102, 13, 12, "ОСТАНОВКА ПО АДРЕСУ");
    toggle(1305, 138, ADDRESS_ENABLE);
    for (i = 0; i < 12; i++) {
        int x = 1730 - i * 34 - 12 * (i / 3);
        if (i < 11) {
            toggle(x, 138, ADDRESS + i);
            number(x, 163, i + 1);
        }
        toggle(x, 453, INSPECT + i);
        number(x, 479, i + 1);
    }
    text(1410, 190, "БЛОКИРОВКА φ");
    text(1516, 190, "СБРОС φ");
    text(1623, 190, "ОСТАНОВКА ПО φ");
    toggle(1435, 223, BLOCK_PHI);
    button(1516, 223, CLEAR_PHI);
    toggle(1597, 223, STOP_PHI);
    text(1340, 272, "СТИРАНИЕ");
    button(1340, 304, ERASE_RIGHT);
    caption(1472, 256, "ПЕЧАТЬ", "ПРОГРАММЫ");
    toggle(1435, 304, PRINT_I);
    toggle(1516, 304, PRINT_II);
    label(1428, 330, 12, 8, "I РЕЖИМ");
    label(1516, 330, 12, 8, "II РЕЖИМ");
    text(1594, 256, "ПЕЧАТЬ");
    label(1594, 272, 12, 8, "ВОСЬМЕРИЧНАЯ");
    toggle(1601, 304, DECIMAL_KEY);
    label(1608, 330, 12, 8, "ДЕСЯТИЧНАЯ");
    text(1702, 240, "ПЕЧАТЬ");
    caption(1702, 256, "СОДЕРЖИМОГО", "СУММАТОРА");
    button(1702, 304, PRINT_SUM);
    label(1517, 349, 12, 11, "ПЕРЕДАЧА УПРАВЛЕНИЯ");
    for (i = 0; i < 7; i++) {
        toggle(1361 + 52 * i, 383, TRANSFER + i);
        number(1361 + 52 * i, 404, i + 1);
    }
    label(1523, 420, 12, 11, "АДРЕС КОНТРОЛЬНОГО РЕГИСТРА");
}
/* Smolnikov (1961), foldout II.8, M330. */
static void desk(void)
{
    int i;
    box(18, 55, 1764, 490, 1);
    box(24, 61, 1752, 454, 1);
    for (i = 0; i < 12; i++) {
        box(41 + 148 * i, 515, 74, 9, 1);
        ring(78 + 148 * i, 534, 3);
    }
    for (i = 0; i < 4; i++)
        screw(36 + 576 * i, 75, 5);
    for (i = 0; i < 2; i++) {
        int x = 883 + i * 34;
        line(x, 516, x, 545);
        screw(x + (i ? 10 : -10), 534, 4);
    }
    for (i = 0; i < 11; i++)
        ring(151 + 148 * i, 524, 3);
    ring(493, 91, 16);
    ring(1375, 91, 16);
    supply();
    plate();
    keyboard();
    transport();
    right_side();
}
static void create_palette(int low)
{
    paper = CreateSolidBrush(low ? RGB(255, 255, 255) : RGB(252, 249, 235));
    ink = CreateSolidBrush(low ? RGB(0, 0, 0) : RGB(23, 26, 25));
    glass = CreateSolidBrush(low ? RGB(255, 255, 255) : RGB(240, 237, 221));
    lit = CreateSolidBrush(low ? RGB(255, 255, 0) : RGB(246, 164, 50));
    rim = CreateSolidBrush(low ? RGB(128, 128, 0) : RGB(178, 88, 16));
    shades[0] = CreateSolidBrush(low ? RGB(192, 192, 192) : RGB(251, 222, 168));
    shades[1] = CreateSolidBrush(low ? RGB(128, 128, 0) : RGB(251, 199, 112));
    shades[2] = CreateSolidBrush(low ? RGB(255, 128, 0) : RGB(250, 179, 73));
}
static void free_palette(void)
{
    DeleteObject(paper);
    DeleteObject(ink);
    DeleteObject(lit);
    DeleteObject(rim);
    DeleteObject(glass);
    DeleteObject(shades[0]);
    DeleteObject(shades[1]);
    DeleteObject(shades[2]);
}
static void render(HDC target, int width, int left, int top, const ConsoleState *s,
                   const ConsoleState *prev)
{
    HGDIOBJ oldpen, oldbrush;
    HPEN pen;
    int low;
    dc = target;
    low = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) <= 8;
    scale = width;
    dx = left;
    dy = top;
    display_state = s;
    create_palette(low);
    pen = CreatePen(PS_SOLID, max(1, px(1)), RGB(23, 26, 25));
    normal_pen = pen;
    quiet = CreatePen(PS_SOLID, max(1, px(1)), low ? RGB(128, 128, 128) : RGB(130, 131, 122));
    oldpen = SelectObject(dc, pen);
    oldbrush = SelectObject(dc, paper);
    if (prev) {
        int i;
        for (i = 0; i < LAMPS; i++)
            if (prev->lamp[i] != s->lamp[i])
                lens_face(lamps[i].x, lamps[i].y, i);
        if (prev->hour != s->hour || prev->minute != s->minute || prev->second != s->second ||
            prev->watch != s->watch)
            clock_face(888, 401);
    } else {
        {
            RECT sheet;
            SetRect(&sheet, dx, dy, dx + width, dy + px(HEIGHT));
            FillRect(dc, &sheet, paper);
        }
        /* Skip the other half of the console in close-ups. The main view
           always traverses both halves to populate the hit rectangles. */
        if (framed) {
            int id = framed - 1;
            if (id >= CONTROLS)
                panel();
            else if (id >= WATCH)
                clock_face(888, 401);
            else {
                dy += px(514);
                if (id < POWER)
                    keyboard();
                else if (id < DRUM_LOCK || id >= DIAL1)
                    supply();
                else if (id < ADDRESS_ENABLE)
                    transport();
                else
                    right_side();
            }
        } else {
            if (!detail_clip || dy + px(560) >= detail_clip->top)
                panel();
            dy += px(514);
            if (!detail_clip || dy <= detail_clip->bottom)
                desk();
        }
    }
    SelectObject(dc, oldbrush);
    SelectObject(dc, oldpen);
    DeleteObject(quiet);
    DeleteObject(pen);
    free_palette();
}

void draw_console(HDC target, int width, int left, int top, const ConsoleState *s)
{
    render(target, width, left, top, s, NULL);
}
void instruments(HDC target, int width, int left, int top, const ConsoleState *s,
                 const ConsoleState *previous)
{
    render(target, width, left, top, s, previous);
}

/* A second viewport must not replace the desk geometry used by hit tests
   and incremental lamp updates. An id of -1 requests a free-moving loupe. */
void detail_view(HDC target, const RECT *area, int width, int x, int y, const ConsoleState *state,
                 int id)
{
    RECT saved_hits[CONTROLS], saved_lenses[LAMPS], r;
    POINT saved_lamps[LAMPS];
    int saved = SaveDC(target);
    if (!saved)
        return;
    memcpy(saved_hits, hits, sizeof hits);
    memcpy(saved_lenses, lenses, sizeof lenses);
    memcpy(saved_lamps, lamps, sizeof lamps);
    IntersectClipRect(target, area->left, area->top, area->right, area->bottom);
    FillRect(target, area, GetStockObject(WHITE_BRUSH));
    detail_clip = area;
    guide_detail = id >= 0;
    render(target, width, (area->left + area->right) / 2 - x, (area->top + area->bottom) / 2 - y,
           state, NULL);
    detail_clip = NULL;
    guide_detail = 0;
    if (id >= 0) {
        r = id < CONTROLS ? hits[id] : lenses[id - CONTROLS];
        InflateRect(&r, 3, 3);
        FrameRect(target, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    RestoreDC(target, saved);
    memcpy(hits, saved_hits, sizeof hits);
    memcpy(lenses, saved_lenses, sizeof lenses);
    memcpy(lamps, saved_lamps, sizeof lamps);
}

/* Frame complete groups in foldout coordinates. Keep the free loupe independent. */
static RECT detail_group(int item)
{
    RECT b;
    int x = centers[item].x, y = centers[item].y;
    if (item < POWER) {
        if (x < 813)
            SetRect(&b, 560, 690, 797, 875);
        else
            SetRect(&b, 797, 690, 1260, 875);
    } else if (item < DRUM_LOCK)
        SetRect(&b, 45, 867, 313, 1019);
    else if (item < MAG_STOP)
        SetRect(&b, 319, 728, 535, 860);
    else if (item < INITIAL)
        SetRect(&b, 290, 880, 612, 1001);
    else if (item < STOP_KEY)
        SetRect(&b, 593, 898, 778, 1000);
    else if (item < REPEAT_KEY)
        SetRect(&b, 778, 898, 1127, 1000);
    else if (item < ADDRESS_ENABLE)
        SetRect(&b, 1126, 880, 1304, 1001);
    else if (item < BLOCK_PHI)
        SetRect(&b, 1277, 605, 1760, 697);
    else if (item < ERASE_RIGHT)
        SetRect(&b, 1340, 698, 1700, 766);
    else if (item < TRANSFER)
        SetRect(&b, 1290, 748, 1765, 861);
    else if (item < INSPECT)
        SetRect(&b, 1327, 860, 1710, 932);
    else if (item < DIAL1)
        SetRect(&b, 1290, 932, 1765, 1014);
    else if (item < WATCH)
        SetRect(&b, 54, 764, 307, 882);
    else if (item < CONTROLS)
        SetRect(&b, 801, 328, 975, 474);
    else if (item < CONTROLS + OP) {
        x = max(331, min(1465, x));
        SetRect(&b, x - 175, y - 25, x + 175, y + 38);
    } else if (item < CONTROLS + PC)
        SetRect(&b, 159, 282, 382, 369);
    else if (item < CONTROLS + COMMAND)
        SetRect(&b, 375, 282, 816, 369);
    else if (item < CONTROLS + PHI)
        SetRect(&b, 948, 282, 1652, 369);
    else if (item < CONTROLS + MODES)
        SetRect(&b, 827, 269, 949, 332);
    else {
        x = max(280, min(1540, x));
        SetRect(&b, x - 141, 397, x + 141, 491);
    }
    return b;
}

/* The idle strip shows both complete registers, grouped by octal digit.
   Render the original glass and bezels without assigning any hit rectangles. */
void instrument_detail(HDC target, RECT area, const ConsoleState *state, int item, int column)
{
    int w = area.right - area.left, h = area.bottom - area.top;
    if (item < 0) {
        int row, i, mid, step = max(3, min(26, (w - 20) / 43)), save = SaveDC(target);

        int low = GetDeviceCaps(target, BITSPIXEL) * GetDeviceCaps(target, PLANES) <= 8;
        if (!save)
            return;
        dc = target;
        display_state = state;
        scale = WIDTH * step / 34;
        dx = dy = 0;
        create_palette(low);
        FillRect(dc, &area, paper);
        SelectObject(dc, GetStockObject(BLACK_PEN));
        SelectObject(dc, paper);
        mid = area.left + w / 2;
        for (row = 0; row < 2; row++) {
            int n = row ? 18 : 37, pitch = row ? min(32, step * 2) : step;
            int length = (n - 1) * pitch + ((n - 1) / 3) * pitch / 2;
            scale = WIDTH * pitch / 34;
            dy = area.top + (row ? 3 : 1) * h / 4 + (row ? 0 : -8);
            for (i = 0; i < n; i++) {
                dx = mid + length / 2 - i * pitch - (i / 3) * pitch / 2;
                socket_outline(0, 0);
                lens_face(0, 0, (row ? COMMAND : SUM) + i);
                if (h >= 136 && pitch >= 12) {
                    int old_scale = scale, old_y = dy;
                    dy += pitch / 2 + 3;
                    scale = min(1550, pitch * WIDTH / 20);
                    number(0, 0, i + 1);
                    scale = old_scale;
                    dy = old_y;
                }
            }
        }
        RestoreDC(dc, save);
        free_palette();
    } else {
        RECT group = detail_group(item), frame, mark;
        int gw = group.right - group.left, gh = group.bottom - group.top;
        int size = max(1, min(2 * WIDTH, min((w - 4) * WIDTH / gw, (h - 2) * WIDTH / gh)));
        int cx, cy, radius;
        frame.left = area.left + (w - gw * size / WIDTH) / 2;
        frame.top = area.top + (h - gh * size / WIDTH) / 2;
        frame.right = frame.left + gw * size / WIDTH;
        frame.bottom = frame.top + gh * size / WIDTH;
        FillRect(target, &area, GetSysColorBrush(COLOR_BTNFACE));
        framed = item + 1;
        detail_view(target, &frame, size,
                    (frame.right - frame.left) / 2 + group.left * size / WIDTH,
                    (frame.bottom - frame.top) / 2 + group.top * size / WIDTH, state, -1);
        framed = 0;
        cx = frame.left + (centers[item].x - group.left) * size / WIDTH;
        cy = frame.top + (centers[item].y - group.top) * size / WIDTH;
        radius = (item < SIGN_PLUS                 ? 11
                  : item == DIAL1 || item == DIAL2 ? 52
                  : item >= CONTROLS               ? 16
                                                   : 21) *
                 size / WIDTH;
        SetRect(&mark, cx - radius, cy - radius, cx + radius + 1, cy + radius + 1);
        if (column) {
            mark.top = frame.top + 2;
            mark.bottom = frame.bottom - 2;
        }
        mark.left = max(frame.left, mark.left);
        mark.right = min(frame.right, mark.right);
        mark.top = max(frame.top, mark.top);
        mark.bottom = min(frame.bottom, mark.bottom);
        /* Leave the inscription and lever tips clear on tight switch rows. */
        if (item >= DRUM_LOCK && item < DIAL1) {
            RECT tick = mark;
            tick.top = cy - radius / 2;
            tick.bottom = cy + radius / 2;
            tick.right = tick.left + 2;
            FillRect(target, &tick, GetSysColorBrush(COLOR_HIGHLIGHT));
            tick.right = mark.right;
            tick.left = tick.right - 2;
            FillRect(target, &tick, GetSysColorBrush(COLOR_HIGHLIGHT));
        } else
            FrameRect(target, &mark, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
}
void illustration(HDC target, int id, int width, int height, const ConsoleState *state,
                  const char *caption)
{
    RECT r;
    HGDIOBJ pen;
    int x = centers[id].x, y = centers[id].y;
    const char *q = caption;
    int count = 0, detail = WIDTH * 2;
    while (*q) {
        readchar(&q);
        count++;
    }
    if (id >= DIAL1 && id < WATCH)
        detail = WIDTH;
    else if (id == WATCH || id == WATCH_RESET) {
        x = 888;
        y = 401;
        detail = (height - 30) * WIDTH / 140;
    } else if (id >= POWER && id < DRUM_LOCK)
        detail = WIDTH * 3 / 2;
    else if (id >= CONTROLS || id < SIGN_PLUS)
        detail = WIDTH * 5 / 2;
    SetRect(&r, 0, 0, width, height - 25);
    detail_view(target, &r, detail, x * detail / WIDTH, y * detail / WIDTH, state, id);
    SetRect(&r, 0, height - 25, width, height);
    FillRect(target, &r, GetSysColorBrush(COLOR_WINDOW));
    pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_WINDOWTEXT));
    if (pen) {
        HGDIOBJ old = SelectObject(target, pen);
        scale = WIDTH;
        dx = dy = 0;
        label(width / 2, height - 20, 13, min(9, (width - 8) / max(count, 1)), caption);
        SelectObject(target, old);
        DeleteObject(pen);
    }
}
