#include "console.h"
#include <string.h>

/* Coordinates are in units of 1/1800 of the full drawing width. */
static HDC dc;
static int scale, dx, dy;
static HBRUSH lit, ink, paper;
static const ConsoleState *display_state;
RECT hits[CONTROLS];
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
/* At small sizes a hinted 3x5 grid keeps counters open. Each octal
   digit selects the three pixels of one row, drawn as horizontal strokes. */
static const char *hint(unsigned c)
{
    static const char *alpha[] = {"25755", "74757", "65656", "74444", "25577", "74647", "55755",
                                  "71217", "55575", "25755", "55655", "35555", "57555", "55755",
                                  "25552", "75555", "65644", "34443", "72222", "55224", "27272",
                                  "55255", "55577", "55711", "55777", "55777", "62757", "45755",
                                  "44656", "61216", "57575", "35355"};
    static const char *digits[] = {"75557", "26227", "71247", "71217", "55711",
                                   "74717", "64757", "71122", "75757", "75713"};
    if (c >= 0x410 && c <= 0x42f)
        return alpha[c - 0x410];
    if (c >= '0' && c <= '9')
        return digits[c - '0'];
    switch (c) {
    case 'I':
        return "72227";
    case '+':
        return "02720";
    case '-':
        return "00700";
    case 'V':
        return "55552";
    case 0x3c6:
        return "27572";
    case 0x3c9:
        return "05557";
    case 0x2116:
        return "57555";
    default:
        return "00000";
    }
}
static void micro_glyph(int x, int y, unsigned c)
{
    const char *rows = hint(c);
    int i, j;
    for (i = 0; i < 5; i++) {
        int mask = rows[i] - '0';
        for (j = 0; j < 3; j++) {
            if (mask & (4 >> j)) {
                MoveToEx(dc, x + j, y + i, NULL);
                while (j < 3 && (mask & (4 >> j)))
                    j++;
                LineTo(dc, x + j, y + i);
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
    ht = max(4, px(h));
    step = px(pitch);
    w = min(max(2, ht * 2 / 3), max(2, step - 2));
    if (n == 1)
        w = max(2, ht * 2 / 3);
    for (i = 0; i < n; i++) {
        unsigned c = readchar(&s);
        const char *p = glyph(c);
        int mid = dx + ((2 * x + (2 * i - n + 1) * pitch) * scale + WIDTH) / (2 * WIDTH);
        int left = mid - w / 2;
        if (scale < 860 && n > 3 && pitch * scale < 3 * WIDTH)
            return;
        if (ht <= 5 || (ht <= 7 && w < 3)) {
            micro_glyph(mid - 1, Y(y) + (ht - 4) / 2, c);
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
static void text(int x, int y, const char *s) { label(x, y, 11, 8, s); }
static void number(int x, int y, int n)
{
    char b[5];
    wsprintfA(b, "%d", n);
    text(x, y, b);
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
        spoke(x, y, i, 48, i % 5 ? 46 : 43);
        if (i % 5 == 0 && i != 30)
            number(x + sx(i, 39), y + sy(i, 39) - 5, i ? i / 5 : 12);
    }
    ring(x, y + 27, 14);
    for (i = 0; i < 60; i += 5)
        spoke(x, y + 27, i, 10, 13);
    spoke(x, y, display_state->second, 0, 45);
    spoke(x, y + 27, display_state->watch, 0, 10);
    hit(WATCH, x + 57, y + 27, 15, 15);
    hit(WATCH_RESET, x - 57, y + 27, 15, 15);
    for (i = 0; i < 2; i++) {
        int pos = i ? display_state->minute : display_state->hour * 5 + display_state->minute / 12;
        int len = i ? 40 : 28;
        spoke(x, y, pos, -5, len);
        spoke(x + 1, y + 1, pos, -4, len);
        disk(x + sx(pos, len - 4), y + sy(pos, len - 4), i ? 2 : 4, ink);
    }
    disk(x, y, 5, ink);
}
static void socket_outline(int x, int y)
{
    static const int nut[] = {-16, 0, -8, -14, 8, -14, 16, 0, 8, 14, -8, 14};
    polygon(x, y, nut, 6);
}
static void lamp(int x, int y, int id)
{
    socket_outline(x, y);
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
    static const int pos[] = {213,  291,  369,  447,  525,  603,  681,  759,
                              1020, 1106, 1192, 1278, 1364, 1450, 1536, 1622};
    static const char *names[][3] = {{"ЗАПИСЬ", "ВОСПРОИЗВЕ-", "ДЕНИЯ С НМЛ"},
                                     {"СЧИТЫВАНИЕ", "С НПЛ"},
                                     {"ПЕЧАТЬ", "РЕЗУЛЬТАТОВ"},
                                     {"ПЕРФОРИ-", "РОВАНИЕ"},
                                     {"I ПЕЧАТЬ", "ПРОГРАММЫ"},
                                     {"II ПЕЧАТЬ", "ПРОГРАММЫ"},
                                     {"МНОГОКРАТ-", "НАЯ ВЫДАЧА"},
                                     {"ОСТАНОВКА"},
                                     {"НЕИСПРАВ-", "НОСТЬ ПИТАНИЯ"},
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
    label(900, 131, 14, 39, "РЕГИСТР АРИФМЕТИЧЕСКОГО УСТРОЙСТВА");
    bank(1605, 168, REG, 36);
    label(900, 208, 14, 36, "КОНТРОЛЬНЫЙ РЕГИСТР");
    bank(1605, 245, CONTROL, 36);
    label(272, 293, 13, 11, "НОМЕР ОПЕРАЦИИ");
    bank(349, 330, OP, 5);
    label(590, 293, 14, 23, "СЧЕТЧИК КОМАНД");
    bank(788, 330, PC, 11);
    label(1295, 293, 14, 43, "РЕГИСТР КОМАНД");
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
            label(pos[i], 435 + 18 * j, 11, 7, names[i][j]);
    }
}
static void toggle(int x, int y, int id)
{
    int d = display_state->key[id] ? -1 : 1;
    hit(id, x, y, 16, 18);
    socket_outline(x, y);
    ring(x, y, 13);
    line(x - 3, y, x - 5, y + 14 * d);
    line(x + 3, y, x + 5, y + 14 * d);
    disk(x, y + 14 * d, 4, display_state->key[id] ? ink : paper);
    ring(x, y, 4);
}
static void button(int x, int y, int id)
{
    hit(id, x, y, 18, 18);
    ring(x, y, 17);
    disk(x, y, 13, display_state->key[id] ? ink : paper);
}
static void meter(void)
{
    int i;
    box(101, 107, 169, 138, 10);
    for (i = 0; i < 4; i++)
        ring(112 + 146 * (i % 2), 118 + 116 * (i / 2), 4);
    box(116, 129, 139, 63, 8);
    for (i = -5; i <= 5; i++) {
        spoke(185, 252, i, 109, 116);
        if (i < 5)
            line(185 + sx(i, 109), 252 + sy(i, 109), 185 + sx(i + 1, 109), 252 + sy(i + 1, 109));
    }
    text(132, 159, "0");
    text(231, 159, "300");
    if (scale > 1450)
        text(185, 139, "150");
    label(185, 155, 14, 10, "V");
    line(185, 188, 185 + sx(display_state->volts / 30 - 5, 108),
         252 + sy(display_state->volts / 30 - 5, 108));
    disk(185, 212, 7, ink);
    text(185, 248, "КОНТРОЛЬ НАПРЯЖЕНИЙ");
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
        ring(x, 310, 20);
        ring(x, 310, 8);
        for (j = 0; j < 12; j++) {
            int k = 5 * j + 2;
            spoke(x, 310, k, 29, 35);
            number(x + sx(k, 46), 304 + sy(k, 42), j + 1);
        }
        spoke(x, 310, display_state->selector[i] * 5 + 2, 8, 27);
    }
    for (i = 0; i < 3; i++) {
        int x = 87 + 93 * i;
        disk(x, 364, 5, display_state->key[POWER + i * 2] ? lit : paper);
        text(x, 374, "ВКЛЮЧЕНО");
        button(x, 406, POWER + i * 2);
        label(x, 429, 11, 7, s[i]);
        button(x, 463, POWER + i * 2 + 1);
        text(x, 487, "ВЫКЛЮЧЕНО");
    }
}
/* Slanted nameplate lettering, drawn independently of the block legends. */
static void inscription(void)
{
    static const int strokes[][2] = {
        {875, 124}, {873, 132}, {875, 135}, {880, 135}, {887, 125}, {882, 140}, {878, 144},
        {873, 144}, {870, 142}, {-1, 0},    {885, 146}, {892, 128}, {890, 133}, {895, 128},
        {899, 128}, {901, 131}, {899, 136}, {895, 139}, {889, 138}, {-1, 0},    {917, 128},
        {912, 128}, {908, 130}, {905, 137}, {907, 139}, {911, 138}, {916, 132}, {918, 128},
        {915, 137}, {916, 139}, {920, 138}, {-1, 0},    {923, 139}, {926, 138}, {932, 128},
        {938, 128}, {935, 137}, {936, 139}, {941, 137}};
    unsigned i;
    for (i = 1; i < sizeof strokes / sizeof strokes[0]; i++) {
        const int *a = strokes[i - 1], *b = strokes[i];
        if (a[0] < 0 || b[0] < 0)
            continue;
        line(a[0], a[1], b[0], b[1]);
        if (scale >= WIDTH - 200)
            line(a[0] + 1, a[1], b[0] + 1, b[1]);
    }
}
static void plate(void)
{
    static const int star[] = {0, -6, 2, -2, 7, -2, 3, 1, 4, 6, 0, 3, -4, 6, -3, 1, -7, -2, -2, -2};
    int i;
    box(775, 69, 270, 99, 7);
    for (i = 0; i < 4; i++)
        ring(783 + 254 * (i % 2), 77 + 83 * (i / 2), 3);
    text(867, 76, "СССР");
    polygon(910, 82, star, 10);
    text(963, 76, "МП И СА");
    label(910, 94, 10, 8, "УНИВЕРСАЛЬНАЯ АВТОМАТИЧЕСКАЯ");
    label(910, 108, 10, 8, "ЦИФРОВАЯ ВЫЧИСЛИТЕЛЬНАЯ МАШИНА");
    for (i = 0; i < 3; i++) {
        line(803 + 5 * i, 128 + 6 * i, 858, 128 + 6 * i);
        line(962, 128 + 6 * i, 1017 - 5 * i, 128 + 6 * i);
    }
    inscription();

    box(801, 146, 52, 17, 1);
    box(967, 146, 52, 17, 1);
    text(827, 149, "1957");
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
            hit(DIGIT + 8 * i + 7 - j, x, y, 12, 10);
            disk(x, y, 9, display_state->key[DIGIT + 8 * i + 7 - j] ? lit : paper);
            number(x, y - 5, 7 - j);
        }
    }
    for (i = 0; i < 3; i++) {
        int x = i == 0 ? 580 : i == 1 ? 813 : 1240;
        int id = i == 0 ? CLEAR_LEFT : i == 1 ? SIGN_PLUS : CLEAR_RIGHT;
        for (j = 0; j < 2; j++) {
            int y = 272 + j * 61;
            hit(id + j, x, y, 12, 16);
            SelectObject(dc, display_state->key[id + j] ? lit : paper);
            box(x - 11, y - 15, 22, 30, 9);
            SelectObject(dc, paper);
            text(x, y - 5, i == 1 ? (j ? "-" : "+") : (j ? "И" : "ВЗ"));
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
                                 {"СБРОСА", "РЕГИСТРА КОМАНД"}};
    int i;
    label(425, 230, 13, 11, "МАГНИТНЫЙ БАРАБАН");
    caption(390, 254, "БЛОКИРОВКА", "ЗАПИСИ");
    text(474, 270, "СТИРАНИЕ");
    toggle(390, 304, DRUM_LOCK);
    button(474, 304, ERASE_LEFT);
    label(396, 383, 13, 10, "МАГНИТНАЯ ЛЕНТА");
    label(540, 383, 13, 10, "ПЕРФОЛЕНТА");
    caption(357, 404, "ОСТАНОВКА", "ПРИ ОБРАЩЕНИИ");
    caption(455, 404, "БЛОКИРОВКА", "ЗАПИСИ");
    caption(550, 404, "ОСТАНОВКА", "ПРИ ОБРАЩЕНИИ");
    toggle(349, 453, MAG_STOP);
    toggle(448, 453, MAG_LOCK);
    toggle(540, 453, TAPE_STOP);
    label(1254, 388, 11, 7, "БЛОКИРОВКА");
    for (i = 0; i < 8; i++) {
        label(x[i], 404, 11, 7, a[i][0]);
        label(x[i], 420, 11, i == 7 ? 6 : 7, a[i][1]);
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
    text(1420, 190, "БЛОКИРОВКА φ");
    text(1516, 190, "СБРОС φ");
    text(1614, 190, "ОСТАНОВКА ПО φ");
    toggle(1435, 223, BLOCK_PHI);
    button(1516, 223, CLEAR_PHI);
    toggle(1597, 223, STOP_PHI);
    text(1340, 272, "СТИРАНИЕ");
    button(1340, 304, ERASE_RIGHT);
    text(1472, 272, "ПЕЧАТЬ ПРОГРАММЫ");
    toggle(1435, 304, PRINT_I);
    toggle(1516, 304, PRINT_II);
    text(1435, 330, "I РЕЖИМ");
    text(1516, 330, "II РЕЖИМ");
    caption(1601, 256, "ПЕЧАТЬ", "ВОСЬМЕРИЧНАЯ");
    toggle(1601, 304, DECIMAL_KEY);
    text(1601, 330, "ДЕСЯТИЧНАЯ");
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
    dc = target;
    scale = width;
    dx = left;
    dy = top;
    display_state = s;
    paper = CreateSolidBrush(GetDeviceCaps(dc, BITSPIXEL) < 8 ? RGB(255, 255, 255)
                                                              : RGB(252, 249, 235));
    ink = CreateSolidBrush(RGB(23, 26, 25));
    lit = CreateSolidBrush(RGB(246, 164, 50));
    shades[0] = CreateSolidBrush(RGB(253, 231, 184));
    shades[1] = CreateSolidBrush(RGB(251, 208, 129));
    shades[2] = CreateSolidBrush(RGB(250, 186, 87));
    pen = CreatePen(PS_SOLID, max(1, px(1)), RGB(23, 26, 25));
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
