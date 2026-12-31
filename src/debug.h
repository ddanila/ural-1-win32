#ifndef URAL_DEBUG_H
#define URAL_DEBUG_H
#include "library.h"
enum {
    DEBUGGER = 710,
    OPEN_STATE,
    SAVE_STATE,
    SAVE_STATE_AS,
    WARN_PAPER,
    HISTORY = 4096,
    MAX_BREAKS = 128
};
typedef struct {
    unsigned first, last, write, enabled;
} Break;
typedef struct {
    unsigned count;
    Break items[MAX_BREAKS];
} Rules;
typedef struct {
    uint64_t s, r;
    unsigned f, flags;
} Sample;
typedef struct {
    Sample before, after;
    uint64_t start, end;
    unsigned seq, pc, cmd, tacts, first, last, writes, device, zone, output, stop, idle, stage;
} Entry;
typedef struct {
    Rules rules;
    Entry *ring, current;
    unsigned total, count;
    BYTE dirty[2048], zones[2048];
    unsigned shadow[2048];
    int target, skip, record_error, memory_error;
    char hit[96];
    FILE *record;
} Debug;
extern Debug *dbg;
void debug_example(int enter);
void debug_reset(void);
void debug_close(void);
void debug_clear(void);
void debug_sync(void);
void debug_before(int stepping);
void debug_after(const struct ural1_event *ev);
int debug_break(unsigned first, unsigned last, int write);
void debug_remove(unsigned i);
int debug_match(unsigned addr, int write);
void debug_format(char *line, const Entry *e);
void decode(char *s, unsigned value);
Entry *history(unsigned n);
enum { BY_WORD, BY_INSTRUCTION, BY_PAIR, BY_PC, BY_WRITE, BY_EVENT, BY_CHANGED };
const char *valid_debug_search(const Search *q);
int debug_find(const Search *q, int trace, int start, int reverse);
int dump_trace(FILE *f);
int dump_drum(FILE *f);
void debug_record(FILE *stream);
int copy_value(HWND owner, const char *text);
void debugger(int open);
int debugger_message(MSG *msg);
void debug_listing(void);
void document_reset(const char *path);
void document_title(void);
int document_dirty(void);
int document_leave(void);
extern int warn_paper;
int paper_confirm(void);
void paper_preserved(void);
unsigned paper_revision(void);
void snapshot_dialog(int save, const char *file);
int snapshot_write(FILE *f);
int snapshot_load(FILE *f, int prompt);
int state_bytes(FILE *f, void *data, unsigned len, int load);
int paper_save(FILE *f);
int paper_stage(FILE *f);
void paper_finish(int commit);
typedef struct {
    unsigned short addr, line, zone;
    unsigned word;
} Mapping;
extern const Mapping *const maps[WORKS + 1];
extern const char *translator_text;
extern const char *const descriptions[32];
extern const char *const operations[32];
int map_line(int which, unsigned pc);
#endif
