#ifndef URAL_SESSION_H
#define URAL_SESSION_H
#include "console.h"
#include "ural1.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct Search {
    const char *title, *label, *hint;
    const char *const *choices;
    const char *(*validate)(const struct Search *);
    int mode, jump;
    char value[96];
} Search;
int request_search(HWND owner, Search *request);

enum Speed { REAL_TIME, SLOW, FAST };
enum Action {
    FIT = 401,
    ACTUAL,
    LARGER,
    SMALLER,
    STATUS,
    RESET_LAYOUT,
    ABOUT,
    HELP,
    EXIT_APP,
    POWER_OFF,
    RESTORE_POWER,
    TACT,
    SPLIT,
    PR_DEC,
    PUNCH_OUTPUT,
    GROUP_COUNT,
    REAL_MODE,
    SLOW_MODE,
    FAST_MODE,
    PAPER,
    DRIVES,
    OPEN_P,
    OPEN_M,
    NEW_M,
    SAVE_M,
    SAVE_AS_M,
    PROTECT_M,
    EJECT_P,
    EJECT_M,
    REWIND_P,
    REWIND_M,
    PROGRAM = 500
};
#define PROGRAMS 6
typedef struct {
    struct ural1 cpu;
    struct ural1_lamps exposure;
    ConsoleState panel;
    enum Speed speed;
    int detached;
    int power, watch, erase, changed, flash, failed;
    DWORD warm_start, watch_start, held, erase_start, flash_start;
    DWORD last_ms, slow_ms, notice_ms;
    uint64_t due;
    char name[2][MAX_PATH], note[180], alert[180];
} Session;
enum { SND_KEY = 1, SND_LEVER = 2, SND_RELAY = 4, SND_PRINT = 8, SND_FEED = 16, SND_TAPE = 32 };
int sound_open(void);
int sound_enabled(void);
void sound_close(void);
void sound_tick(void);
void sound_event(unsigned event);
extern int animations;
extern Session run;
extern HWND desk_window;
extern const char *program_names[PROGRAMS];
extern char *programs[PROGRAMS];
void warning(const char *text);
void message(const char *text);
void rebase(DWORD now);
void action(int id, DWORD now);
void advance(DWORD now);
void project(DWORD now);
const char *stop_label(unsigned stop);
const char *reason(void);
void lamp_hint(int id, char *buf);
void control_hint(int id, char *buf);
void octal(char *s, uint64_t v, int n);
void fresh(void);
int available(int id);
int mount_blank(void);
int mount_text(int magnetic, const char *name, const char *text);
int tape_command(int id);
int safe_to_close(void);
int tape_enabled(int id);
int paper_message(MSG *msg);
int drive_message(MSG *msg);
void drives_view(int open);
void feed_tick(DWORD now);
unsigned long paper_unread(void);
int paper_jump(unsigned long page);
void paper_find(const char *query, int reverse);
void print_view(int open);
void tools_close(void);
int print_event(const struct ural1_event *ev);
int choose_file(HWND owner, char *path, int kind, int save);
int save_file(HWND owner, const char *path, int (*writer)(FILE *));
int save_zones(FILE *out);
int save_text(FILE *out);
enum ViewId { V_DESK, V_PAPER, V_DRIVES, V_LIBRARY, V_LISTING, V_DEBUG, VIEW_COUNT };
enum { FLOATING, OPERATOR_DESK, RESEARCH };
enum { PREPARE_VIEW = 2 };
extern int workspace;
int arrange_workspace(int mode);
void views_init(void);
void views_reset(void);
void views_save(void);
void view_attach(HWND w, int id);
int view_show(int id);
int source_view(HWND source);
#define RECENTS 6
extern char recent[RECENTS][MAX_PATH];
extern int recent_type[RECENTS], keep_history;
void remember(int kind, const char *path);
int open_tape(int mag, const char *file);
void lamp_value(int id, char *buf);
const char *roman(unsigned index);
int reference(HWND owner, int topic);
void illustration(HDC target, int id, int width, int height, const ConsoleState *state,
                  const char *caption);
int pref_read(const char *key, int fallback, int low, int high);
void pref_write(const char *key, int value);
void debug_preferences(int save);
void paper_preferences(int save);
#endif
