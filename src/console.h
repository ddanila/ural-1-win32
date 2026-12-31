#ifndef URAL_CONSOLE_H
#define URAL_CONSOLE_H
#include <windows.h>
#define WIDTH 1800
#define HEIGHT 1080
/* Fixed identifiers for the foldouts. Bits run from least significant to most. */
enum Lamp {
    SUM = 0,
    REG = 37,
    CONTROL = 73,
    OP = 109,
    PC = 114,
    COMMAND = 125,
    PHI = 143,
    OMEGA,
    MODES,
    LAMPS = MODES + 16
};
enum Control {
    DIGIT = 0,
    SIGN_PLUS = 144,
    SIGN_MINUS,
    CLEAR_LEFT,
    ENTER_LEFT,
    CLEAR_RIGHT,
    ENTER_RIGHT,
    POWER,
    DRUM_LOCK = POWER + 6,
    ERASE_LEFT,
    MAG_STOP,
    MAG_LOCK,
    TAPE_STOP,
    INITIAL,
    RESET,
    STOP_KEY,
    RUN,
    STEP,
    SKIP,
    REPEAT_KEY,
    HOLD,
    ADDRESS_ENABLE,
    ADDRESS,
    BLOCK_PHI = ADDRESS + 11,
    CLEAR_PHI,
    STOP_PHI,
    ERASE_RIGHT,
    PRINT_I,
    PRINT_II,
    DECIMAL_KEY,
    PRINT_SUM,
    TRANSFER,
    INSPECT = TRANSFER + 7,
    DIAL1 = INSPECT + 12,
    DIAL2,
    WATCH,
    WATCH_RESET,
    CONTROLS
};
typedef struct {
    BYTE lamp[LAMPS], key[CONTROLS], disabled[CONTROLS];
    int pressed;
    int hour, minute, second, watch, volts, selector[2];
} ConsoleState;
void instrument_detail(HDC target, RECT area, const ConsoleState *state, int item, int column);
void detail_view(HDC target, const RECT *area, int width, int x, int y, const ConsoleState *state,
                 int id);
void draw_console(HDC dc, int width, int left, int top, const ConsoleState *state);
extern RECT hits[CONTROLS], lenses[LAMPS];
void instruments(HDC target, int width, int left, int top, const ConsoleState *s,
                 const ConsoleState *previous);
#endif
