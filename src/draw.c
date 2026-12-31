#include "console.h"
#include <string.h>

/* Coordinates are in units of 1/1800 of the full drawing width. */
static HDC dc;
static int scale, dx, dy;
static HBRUSH lit, ink, paper;
static const ConsoleState *display_state;
RECT hits[CONTROLS], lenses[LAMPS];
static HPEN quiet, normal_pen;
static POINT lamps[LAMPS];
static HBRUSH shades[3];
static int px(int n);
static void hit(int id, int x, int y, int rx, int ry)
{
    SetRect(hits + id, dx + px(x - rx), dy + px(y - ry), dx + px(x + rx) + 1, dy + px(y + ry) + 1);
}
static HBRUSH light(int id)
{
    int b = display_state->lamp[id];
    return !b ? paper : b < 40 ? shades[0] : b < 120 ? shades[1] : b < 210 ? shades[2] : lit;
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

/* Original single-stroke alphabet. Digit pairs are x,y on a 4 by 6 grid.
   A space lifts the pen. Source legends are UTF-8 even on ANSI Windows. */
static const char *letters[] = {
    /* А Б В Г */ "062046 1434",
    "40000636453403",
    "060030414233033344453606",
    "060040",
    /* Д Е Ж З */ "0605152030354546 0545",
    "40000646 0333",
    "0046 4006 2026",
    "0030414233233344453606",
    /* И Й К Л */ "00064046",
    "02064246 102130",
    "0006 400346",
    "0615204046",
    /* М Н О П */ "0600234046",
    "0006 4046 0343",
    "011030414536160501",
    "06004046",
    /* Р С Т У */ "06003041423303",
    "401001051646",
    "0040 2026",
    "0023 40241606",
    /* Ф Х Ц Ч */ "021131424435150402 2026",
    "0046 4006",
    "00053530 354546",
    "0003134340 4346",
    /* Ш Щ Ъ Ы */ "00064640 2026",
    "00054540 2025 4546",
    "00101636453413",
    "00061625241303 4046",
    /* Ь Э Ю Я */ "000636453403",
    "003041453606 1343",
    "0006 0323 21304145362621",
    "0623130201104046 1343"};
static const char *glyph(unsigned c)
{
    static const char *num[] = {
        "011030414536160501",      "122026 0646", "01103041420646",
        "003041423323 3344453606", "3036 300444", "4000033344453606",
        "30100105163645443303",    "004016",      "133342413010011213041636454433",
        "4333130201103041453616"};
    if (c >= '0' && c <= '9')
        return num[c - '0'];
    if (c >= 0x410 && c <= 0x42f)
        return letters[c - 0x410];
    switch (c) {
    case 0x3c6:
        return letters[20];
    case 0x3c9:
        return "120516252336453442";
    case 0x2116:
        return "06002620 304142333130 3444";
    case 'I':
        return "0040 2026 0646";
    case 'V':
        return "002640";
    case '+':
        return "0343 2026";
    case '-':
        return "0343";
    case '.':
        return "2526";
    case '/':
        return "0640";
    default:
        return "";
    }
}
/* Narrow engraved capitals for small sizes. Each hex digit is one
   four-pixel scan line. Wide headings use the stroke outlines. */
static const char *face(unsigned c)
{
    static const char *caps[] = {
        "699f999", "f88e99e", "e99e99e", "f888888", "355559f", "f88e88f", "9996999", "e11611e",
        "99bbdd9", "669bbd9", "99acaa9", "7555599", "9ff9999", "999f999", "6999996", "f999999",
        "e99e888", "7888887", "7222222", "999711e", "26bb662", "9966699", "aaaaaf1", "9997111",
        "999999f", "99999f1", "c446556", "99dddb9", "888e99e", "e11711e", "bddd99b", "7997599"};
    static const char *digits[] = {"6999996", "2622227", "691124f", "e11611e", "1399f11",
                                   "f88e11e", "688e996", "f112244", "6996996", "6997116"};
    if (c >= 0x410 && c <= 0x42f)
        return caps[c - 0x410];
    if (c >= '0' && c <= '9')
        return digits[c - '0'];
    switch (c) {
    case 'I':
        return "7222227";
    case 'V':
        return "9999966";
    case '+':
        return "002f200";
    case '-':
        return "000f000";
    case 0x3c6:
        return "026bb62";
    case 0x3c9:
        return "00999f6";
    case 0x2116:
        return "8bdd999";
    default:
        return "0000000";
    }
}
static void small_type(int x, int y, unsigned c, int narrow, int short_cap)
{
    const char *rows = face(c);
    static const char *compact[] = {
        "2557555", "7446556", "6556556", "7444444", "2333557", "7446447", "5552555", "6112116",
        "5557755", "2055755", "5564655", "3333555", "5775555", "5557555", "2555552", "7555555",
        "6556444", "3444443", "7222222", "5553116", "2277722", "5552555", "5555571", "5553111",
        "5555557", "5555571", "6222333", "5555775", "4446556", "6113116", "5777755", "3553355"};
    int j;
    if (narrow && c >= 0x410 && c <= 0x42f)
        rows = compact[c - 0x410];
    for (j = 0; j < 7; j++) {
        int yy = y + j;
        int v = rows[j] > '9' ? rows[j] - 'a' + 10 : rows[j] - '0', i;
        if (short_cap) {
            if (j == 2 || j == 4)
                continue;
            yy -= (j > 2) + (j > 4);
        }
        /* In a four-pixel advance collapse the two interior columns. */
        if (narrow && !(c >= 0x410 && c <= 0x42f))
            v = ((v & 8) >> 1) | ((v & 6) ? 2 : 0) | (v & 1);
        for (i = narrow; i < 4; i++) {
            int b = 8 >> i;
            if (v & b) {
                MoveToEx(dc, x + i, yy, NULL);
                while (i < 4 && (v & (8 >> i)))
                    i++;
                LineTo(dc, x + i, yy);
            }
        }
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
static void label(int x, int y, int h, int pitch, const char *s)
{
    int n = 0, i, w, ht, step;
    const char *q = s;
    while (*q) {
        readchar(&q);
        n++;
    }
    if (!n)
        return;
    ht = max(4, px(h));
    step = px(pitch);
    if (scale < 860 && n > 3 && step < 4)
        return;
    if (scale < 860 && n <= 3 && ht <= 5 && strspn(s, "0123456789") == strlen(s) && *s >= '0' &&
        *s <= '9') {
        static const char *tiny[] = {"75557", "26227", "71247", "71217", "55711",
                                     "74717", "64757", "71122", "75757", "75717"};
        for (i = 0; i < n; i++) {
            int row, j;
            for (row = 0; row < 5; row++)
                for (j = 0; j < 3; j++)
                    if ((tiny[s[i] - '0'][row] - '0') & (4 >> j)) {
                        int a = X(x) - 2 * n + 1 + 4 * i + j;
                        MoveToEx(dc, a, Y(y) + row, NULL);
                        LineTo(dc, a + 1, Y(y) + row);
                    }
        }
        return;
    }
    if (n == 1)
        step = max(5, step);
    if (scale >= 860 && scale < 1230 && pitch <= 8)
        step = 4;
    w = min(max(3, (ht * 2 + 1) / 3), max(3, step - 2));
    if (n == 1)
        w = max(3, ht * 2 / 3);
    for (i = 0; i < n; i++) {
        unsigned c = readchar(&s);
        const char *p = glyph(c);
        int mid = X(x) + ((2 * i - n + 1) * pitch * scale) / (2 * WIDTH);
        int left = mid - w / 2;
        if (scale < 860 && ht <= 6) {
            small_type(mid - 2, Y(y), c, 1, 1);
            continue;
        }
        if (scale >= 860 && (ht <= 7 || (ht <= 9 && w < 5))) {
            int advance = max(4, step);
            int start = X(x) - (n * advance) / 2 + (advance == 5 ? 1 : 0);
            small_type(start + i * advance, Y(y) + (ht - 6) / 2, c, advance < 5, 0);
            continue;
        }
        while (*p) {
            POINT v[20];
            int a = 0;
            while (*p && *p != ' ') {
                v[a].x = left + ((*p++ - '0') * w + 2) / 4;
                v[a++].y = Y(y) + ((*p++ - '0') * ht + 3) / 6;
            }
            if (a > 1)
                Polyline(dc, v, a);
            if (*p)
                p++;
        }
    }
}
static void text(int x, int y, const char *s) { label(x, y, 12, 9, s); }
static void number(int x, int y, int n)
{
    char b[5];
    wsprintfA(b, "%d", n);
    label(x, y, 11, 9, b);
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
    }
    ring(x, y, 57);
    ring(x, y, 53);
    ring(x, y, 49);
    for (i = 0; i < 60; i++) {
        spoke(x, y, i, 48, i % 5 ? 46 : 42);
        if (i % 5 == 0 && i != 30)
            number(x + sx(i, 39), y + sy(i, 39) - 5, i ? i / 5 : 12);
    }
    ring(x, y + 27, 14);
    if (scale >= WIDTH)
        ring(x, y + 27, 12);
    for (i = 0; i < 60; i += 5)
        spoke(x, y + 27, i, 10, 13);
    spoke(x, y, display_state->second, -11, 45);
    spoke(x, y + 27, display_state->watch, 0, 10);
    hit(WATCH, x + 57, y + 27, 15, 15);
    hit(WATCH_RESET, x - 57, y + 27, 15, 15);
    for (i = 0; i < 2; i++) {
        int pos = i ? display_state->minute : display_state->hour * 5 + display_state->minute / 12;
        int len = i ? 40 : 28;
        int half = i ? 2 : 4;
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
static void lamp(int x, int y, int id)
{
    SetRect(lenses + id, X(x - 15), Y(y - 14), X(x + 15) + 1, Y(y + 14) + 1);
    socket_outline(x, y);
    if (scale >= WIDTH)
        ring(x, y, 13);
    lamps[id].x = x;
    lamps[id].y = y;
    disk(x, y, 11, light(id));
}
static void bank(int x, int y, int id, int count)
{
    int bit;
    for (bit = 0; bit < count; bit++) {
        int a = x - 35 * bit - 13 * (bit / 3);
        if (id == REG && bit == 35)
            a = 200;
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
    box(105, 20, 1590, 504, 1);
    ring(119, 74, 8);
    ring(1681, 74, 8);
    box(132, 38, 1536, 468, 32);
    box(140, 46, 1520, 452, 26);
    label(900, 54, 17, 120, "СУММАТОР");
    bank(1605, 91, SUM, 37);
    label(900, 130, 16, 39, "РЕГИСТР АРИФМЕТИЧЕСКОГО УСТРОЙСТВА");
    bank(1605, 168, REG, 36);
    label(900, 207, 16, 36, "КОНТРОЛЬНЫЙ РЕГИСТР");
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
    clock_face(888, 401);
    label(492, 378, 14, 38, "РЕЖИМЫ РАБОТЫ");
    label(1110, 378, 13, 12, "ПРИЧИНЫ ОСТАНОВКИ");
    label(1440, 378, 14, 24, "НЕ ВЫКЛЮЧЕНО");
    for (i = 0; i < 16; i++) {
        lamp(pos[i], 414, MODES + i);
        for (j = 0; j < 3 && names[i][j]; j++)
            label(pos[i], 435 + 18 * j, 12, 8, names[i][j]);
    }
}
static void toggle(int x, int y, int id)
{
    int d = display_state->key[id] ? -1 : 1;
    int tip = display_state->pressed == id ? 7 : 15;
    SelectObject(dc, display_state->disabled[id] ? quiet : normal_pen);
    hit(id, x, y, 16, 18);
    socket_outline(x, y);
    ring(x, y, 13);
    line(x - 3, y, x - 5, y + tip * d);
    line(x + 3, y, x + 5, y + tip * d);
    disk(x, y + tip * d, 4, display_state->key[id] ? ink : paper);
    ring(x, y, 4);
    SelectObject(dc, normal_pen);
}
static void button(int x, int y, int id)
{
    int pushed = display_state->pressed == id;
    hit(id, x, y, 20, 20);
    SelectObject(dc, display_state->disabled[id] ? quiet : normal_pen);
    disk(x, y, 17, pushed ? ink : paper);
    disk(x, y + (pushed ? 2 : -1), pushed ? 11 : 13,
         display_state->key[id] && id >= DRUM_LOCK ? lit : paper);
    if (pushed)
        ring(x, y + 2, 8);
    SelectObject(dc, normal_pen);
}
static void meter(void)
{
    int i;
    box(101, 107, 169, 138, 10);
    for (i = 0; i < 4; i++)
        ring(112 + 146 * (i % 2), 118 + 116 * (i / 2), 4);
    box(116, 129, 139, 63, 8);
    for (i = -5; i <= 5; i++) {
        spoke(185, 252, i, 109, i % 5 ? 115 : 119);
        if (i < 5)
            line(185 + sx(i, 109), 252 + sy(i, 109), 185 + sx(i + 1, 109), 252 + sy(i + 1, 109));
    }
    text(132, 165, "0");
    text(236, 165, "300");
    if (scale > 1450)
        label(185, 148, 9, 7, "150");
    label(185, 163, 14, 10, "V");
    {
        int v = display_state->volts, pos = v / 30 - 5, rem = v % 30;
        int tx = (sx(pos, 108) * (30 - rem) + sx(pos + 1, 108) * rem) / 30;
        int ty = (sy(pos, 108) * (30 - rem) + sy(pos + 1, 108) * rem) / 30;
        line(185 + tx * 62 / (-ty), 190, 185 + tx, 252 + ty);
    }
    ring(185, 213, 8);
    line(180, 218, 190, 208);
    label(185, 249, 11, 8, "КОНТРОЛЬ НАПРЯЖЕНИЙ");
}
static void supply(void)
{
    int i, j;
    static const char *s[] = {"СЕТЬ", "НАКАЛ-СМЕЩЕНИЕ", "АНОД"};
    meter();
    for (i = 0; i < 2; i++) {
        int x = 117 + i * 130;
        hit(DIAL1 + i, x, 310, 36, 36);
        ring(x, 310, 28);
        ring(x, 310, 21);
        ring(x, 310, 8);
        for (j = 0; j < 12; j++) {
            int k = 5 * j + 2;
            spoke(x, 310, k, 29, 35);
            number(x + sx(k, 46), 304 + sy(k, 42), j + 1);
        }
        j = display_state->selector[i] * 5 + 2;
        spoke(x, 310, j, -17, 27);
        disk(x + sx(j, 17), 310 + sy(j, 17), 4, ink);
    }
    for (i = 0; i < 3; i++) {
        int x = 87 + 93 * i;
        disk(x, 364, 5, display_state->key[POWER + i * 2] ? lit : paper);
        label(x, 374, 12, 8, "ВКЛЮЧЕНО");
        button(x, 406, POWER + i * 2);
        label(x, 429, 11, 7, s[i]);
        button(x, 463, POWER + i * 2 + 1);
        text(x, 487, "ВЫКЛЮЧЕНО");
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
            points[i].x = X(910) + (path[i][0] - 820) * px(130) / 933;
            points[i].y = Y(122) + (path[i][1] - 300) * px(26) / 312;
        } else {
            points[i].x = X(910) + (path[i][0] - 820) * px(40) / 270;
            points[i].y = Y(150) + (path[i][1] - 587) * px(16) / 124;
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
    box(775, 69, 270, 99, 7);
    for (i = 0; i < 4; i++)
        ring(783 + 254 * (i % 2), 77 + 83 * (i / 2), 3);
    text(867, 75, "СССР");
    polygon(910, 82, star, 10);
    text(963, 75, "МП И СА");
    label(910, 90, 10, 8, "УНИВЕРСАЛЬНАЯ АВТОМАТИЧЕСКАЯ");
    label(910, 105, 10, 8, "ЦИФРОВАЯ ВЫЧИСЛИТЕЛЬНАЯ МАШИНА");
    for (i = 0; i < 3; i++) {
        line(792 + 5 * i, 126 + 7 * i, 826, 126 + 7 * i);
        line(995, 126 + 7 * i, 1028 - 5 * i, 126 + 7 * i);
    }
    engraving(script, LENGTH(script), script_sizes, LENGTH(script_sizes));

    box(801, 146, 52, 17, 1);
    box(967, 146, 52, 17, 1);
    text(827, 149, "1957");
    if (scale >= 1550)
        engraving(monogram, LENGTH(monogram), monogram_sizes, LENGTH(monogram_sizes));
    else
        text(910, 151, "САМ");
    text(993, 149, "№ 009");
}
static void keyboard(void)
{
    int i, j;
    box(561, 181, 698, 180, 10);
    for (i = 0; i < 18; i++) {
        int x = 612 + 31 * i + 6 * (i / 3) + (i >= 6 ? 39 : 0);
        for (j = 0; j < 8; j++) {
            int y = 197 + 21 * j;
            int key = DIGIT + 8 * i + 7 - j;
            hit(key, x, y, 14, 10);
            SelectObject(dc, display_state->disabled[key] ? quiet : normal_pen);
            if (display_state->pressed == key)
                y++;
            disk(x, y, display_state->pressed == key ? 8 : 9,
                 display_state->key[key] ? lit : paper);
            if (display_state->key[key] || display_state->pressed == key)
                line(x - 5, y + 7, x + 5, y + 7);
            number(x, y - 5, 7 - j);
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
    caption(383, 254, "БЛОКИРОВКА", "ЗАПИСИ");
    text(478, 270, "СТИРАНИЕ");
    toggle(390, 304, DRUM_LOCK);
    button(474, 304, ERASE_LEFT);
    label(398, 372, 14, 10, "МАГНИТНАЯ ЛЕНТА");
    label(553, 374, 14, 10, "ПЕРФОЛЕНТА");
    caption(349, 392, "ОСТАНОВКА", "ПРИ ОБРА-");
    text(349, 424, "ЩЕНИИ");
    label(448, 400, 12, 8, "БЛОКИРОВКА");
    text(448, 416, "ЗАПИСИ");
    caption(540, 392, "ОСТАНОВКА", "ПРИ ОБРА-");
    text(540, 424, "ЩЕНИИ");
    toggle(349, 453, MAG_STOP);
    toggle(448, 453, MAG_LOCK);
    toggle(540, 453, TAPE_STOP);
    label(1254, 374, 12, 8, "БЛОКИРОВКА");
    for (i = 0; i < 8; i++) {
        label(x[i], i == 7 ? 390 : 404, 12, 8, a[i][0]);
        if (i == 7) {
            label(x[i], 406, 11, 8, "РЕГИСТРА");
            label(x[i], 422, 11, 8, "КОМАНД");
        } else
            label(x[i], 420, 12, 8, a[i][1]);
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
    for (i = 0; i < 4; i++) {
        int x = 40 + 573 * i;
        ring(x, 75, 5);
        line(x - 4, 79, x + 4, 71);
    }
    ring(493, 91, 16);
    ring(1375, 91, 16);
    supply();
    plate();
    keyboard();
    transport();
    right_side();
}
static void render(HDC target, int width, int left, int top, const ConsoleState *s,
                   const ConsoleState *prev)
{
    HGDIOBJ oldpen, oldbrush;
    HPEN pen;
    int low;
    dc = target;
    low = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 8;
    scale = width;
    dx = left;
    dy = top;
    display_state = s;
    paper = CreateSolidBrush(low ? RGB(255, 255, 255) : RGB(252, 249, 235));
    ink = CreateSolidBrush(RGB(23, 26, 25));
    lit = CreateSolidBrush(low ? RGB(255, 255, 0) : RGB(246, 164, 50));
    shades[0] = CreateSolidBrush(low ? RGB(192, 192, 192) : RGB(251, 222, 168));
    shades[1] = CreateSolidBrush(low ? RGB(128, 128, 0) : RGB(251, 199, 112));
    shades[2] = CreateSolidBrush(low ? RGB(255, 128, 0) : RGB(250, 179, 73));
    pen = CreatePen(PS_SOLID, max(1, px(1)), RGB(23, 26, 25));
    normal_pen = pen;
    quiet = CreatePen(PS_SOLID, max(1, px(1)), low ? RGB(128, 128, 128) : RGB(130, 131, 122));
    oldpen = SelectObject(dc, pen);
    oldbrush = SelectObject(dc, paper);
    if (prev) {
        int i;
        for (i = 0; i < LAMPS; i++)
            if (prev->lamp[i] != s->lamp[i])
                disk(lamps[i].x, lamps[i].y, 11, light(i));
        if (prev->hour != s->hour || prev->minute != s->minute || prev->second != s->second ||
            prev->watch != s->watch)
            clock_face(888, 401);
    } else {
        {
            RECT sheet;
            SetRect(&sheet, dx, dy, dx + width, dy + px(HEIGHT));
            FillRect(dc, &sheet, paper);
        }
        panel();
        dy += px(514);
        desk();
    }
    SelectObject(dc, oldbrush);
    SelectObject(dc, oldpen);
    DeleteObject(quiet);
    DeleteObject(pen);
    DeleteObject(paper);
    DeleteObject(ink);
    DeleteObject(lit);
    DeleteObject(shades[0]);
    DeleteObject(shades[1]);
    DeleteObject(shades[2]);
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
