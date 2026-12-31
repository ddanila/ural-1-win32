#ifndef URAL_LIBRARY_H
#define URAL_LIBRARY_H
#include "session.h"
#define WORKS 105
typedef struct {
    const unsigned char *deck, *translator, *drum;
    const char *listing, *tape, *inputs, *expected, *paper, *s, *r;
    unsigned pc, tacts, translation, phi;
} Bundle;
typedef struct {
    const char *id, *title, *source, *variant, *replay, *result, *comparison;
    int category;
    const Bundle *bundle;
} Work;
extern const Work catalog[WORKS];
enum Outcome { ACTIVE, VERIFIED, MISMATCH, INTERRUPTED, FAILED };
enum {
    ADD_LESSON = WORKS,
    LOOP_LESSON,
    LIBRARY = 600,
    LESSONS,
    LESSON2,
    BACK,
    RESTART,
    CANCEL_JOB
};
typedef struct {
    int active, id, translating, translated, loaded, started;
    enum Outcome outcome;
    unsigned tacts, lines;
    const char *remaining;
    char detail[240];
} Example;
extern Example example;
int begin_example(int id, DWORD now);
void end_example(DWORD now);
void cancel_example(void);
void example_tick(const struct ural1_event *ev, DWORD now);
int example_allows(int id);
void switch_paper(int restore);
void check_output(const char *line);
void library_command(int id);
void library_layout(int width, int y, int h);
void library_update(void);
int library_message(MSG *msg);
int recommended_control(void);
const char *control_purpose(int id);
void guide_cue(HDC dc);
#endif
