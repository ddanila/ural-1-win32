#include "debug.h"
#include <ctype.h>

/* All three views are reused. The browser never takes ownership of a session. */
enum {
    QUERY = 900,
    CATEGORY,
    LIVE,
    INDEX,
    DETAILS,
    PLAY,
    LISTING,
    COPY,
    EXPORT,
    PREV,
    NEXT,
    PRIMARY,
    DEBUG_PLAY,
    LINK_PC,
    LINE_BREAK,
    CLEAR_QUERY,
    FIND_SOURCE,
    GOTO_SOURCE,
    SECONDARY
};
static HWND search_label, mapping, clear_query, find_source, goto_source, work_title;
static HWND browser, query, category, live, index_box, details, play, listing, summary;
static HWND debug_play, link_pc, line_break;
static int linked, last_line, page_base;
static HWND reader, editor, prev_page, next_page, position;
static HWND guide, heading, body, primary, secondary, restart, cancel_job, return_key, paper_button,
    more;
static int selected = -1, view_id, shown_page, pages;
static const char *starts[64];
static const char *categories[] = {"Standard routines", "PFK relocation", "Ural-Era translator",
                                   "Chapter VII applications", "Chapter VII exercises"};
static const char *origins[] = {"Smolnikov routine", "Smolnikov relocation loader",
                                "Reconstructed translator", "Reconstructed application",
                                "Reconstructed exercise"};
static const char *outcomes[] = {"Running", "Verified", "Mismatch", "Interrupted", "Failed"};
static const char *lesson_names[] = {"Guide 1 - Add 1 and 2", "Guide 2 - A loop"};
static LRESULT CALLBACK view_proc(HWND, UINT, WPARAM, LPARAM);

static HWND child(HWND owner, const char *type, const char *text, DWORD style, int id)
{
    HWND w = CreateWindow(type, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, owner, (HMENU)id,
                          GetModuleHandle(NULL), NULL);
    SendMessage(w, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
    return w;
}
static HWND label_box(HWND w, const char *s)
{
    return child(w, "STATIC", s, SS_LEFT | SS_NOPREFIX, 0);
}
static HWND button_box(HWND w, const char *s, int id)
{
    return child(w, "BUTTON", s, WS_TABSTOP | BS_PUSHBUTTON, id);
}
static HWND view(const char *title, int width, int height)
{
    WNDCLASS wc;
    static ATOM registered;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    memset(&wc, 0, sizeof wc);
    wc.lpszClassName = "UralSoftware";
    wc.lpfnWndProc = view_proc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(5));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    if (!registered)
        registered = RegisterClass(&wc);
    if (!registered)
        return NULL;
    width = min(sw - 10, width);
    height = min(sh - 42, height);
    return CreateWindow(wc.lpszClassName, title,
                        width ? WS_OVERLAPPEDWINDOW : WS_CHILD | WS_CLIPCHILDREN, (sw - width) / 2,
                        (sh - height) / 3, width, height, desk_window, NULL, wc.hInstance, NULL);
}
static void put(HWND w, int x, int y, int width, int height)
{
    MoveWindow(w, x, y, max(1, width), max(1, height), TRUE);
}
static void enabled(HWND w, int on)
{
    if (!!IsWindowEnabled(w) != !!on)
        EnableWindow(w, on);
}
static void change(HWND w, const char *s)
{
    char old[512];
    GetWindowText(w, old, sizeof old);
    if (strcmp(old, s))
        SetWindowText(w, s);
}
static int contains(const char *s, const char *q)
{
    unsigned n = strlen(q);
    if (!n)
        return 1;
    while (*s) {
        if (!strnicmp(s, q, n))
            return 1;
        s++;
    }
    return 0;
}
static int matches(const Work *r, const char *query_text)
{
    char word[100];
    while (*query_text) {
        size_t n;
        query_text += strspn(query_text, " \t");
        n = strcspn(query_text, " \t");
        if (!n)
            break;
        if (n >= sizeof word)
            return 0;
        memcpy(word, query_text, n);
        word[n] = 0;
        if (!contains(r->id, word) && !contains(r->title, word) && !contains(r->source, word) &&
            !contains(categories[r->category], word) && !contains(r->variant, word))
            return 0;
        query_text += n;
    }
    return 1;
}
static const char *library_status(void)
{
    if (selected < 0)
        return "No matches. Clear the filter.";
    if (!catalog[selected].bundle)
        return "Reference only. No runnable tape.";
    if (run.erase)
        return "Wait for drum erase to finish.";
    if (run.cpu.device)
        return "Finish or reset the transfer first.";
    if (!run.cpu.stop)
        return "Press F6 to stop the console first.";
    return "Ready. Enter runs this example.";
}
static void selection(void)
{
    char data[4096];
    int i = SendMessage(index_box, LB_GETCURSEL, 0, 0);
    const Work *row;
    const Bundle *b;
    selected = i == LB_ERR ? -1 : SendMessage(index_box, LB_GETITEMDATA, i, 0);
    enabled(listing, selected >= 0 && catalog[selected].bundle);
    enabled(play, selected >= 0 && catalog[selected].bundle && run.cpu.stop && !run.cpu.device &&
                      !run.erase);
    enabled(debug_play, IsWindowEnabled(play));
    change(summary, library_status());
    change(work_title, selected < 0 ? "No selection" : catalog[selected].title);
    if (selected < 0) {
        SetWindowText(details, "No matches.\r\n\r\nTry a shorter title or scan number, choose All "
                               "categories or clear Available to run.");
        return;
    }
    row = &catalog[selected];
    b = row->bundle;
    sprintf(data, "%s   |   %s\r\n\r\n%s   /   %s\r\nSource scans  %s\r\nVariant  %s\r\n\r\n",
            row->id, b ? "Available to run" : "Catalogue only", categories[row->category],
            origins[row->category], row->source, row->variant);
    if (b)
        sprintf(data + strlen(data),
                "INPUT\r\n%s\r\n\r\nEXPECTED RESULT\r\n%s\r\n\r\n%s\r\n%u execution tacts   /   "
                "Printed lines  %u"
                "\r\n\r\n",
                b->inputs, b->expected,
                b->translator ? "Translate to blank magnetic tape, then reload"
                              : "Punched loader and magnetic tape",
                b->tacts, (unsigned)(strlen(b->paper) / 13));
    sprintf(data + strlen(data), "RESEARCH RESULT\r\n%s\r\n\r\n%s\r\n\r\nRESEARCH REPLAY\r\n%s",
            row->result, row->comparison, row->replay);
    SetWindowText(details, data);
}
static void filter(void)
{
    char q[100], title[180], line[120];
    int i, n = 0, available_count = 0, sel = 0;
    int group = SendMessage(category, CB_GETCURSEL, 0, 0);
    int only = SendMessage(live, BM_GETCHECK, 0, 0);
    GetWindowText(query, q, sizeof q);
    enabled(clear_query, *q != 0);
    SendMessage(index_box, WM_SETREDRAW, FALSE, 0);
    SendMessage(index_box, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < WORKS; i++) {
        const Work *r = catalog + i;
        int pos;
        if ((group > 0 && group - 1 != r->category) || (only && !r->bundle))
            continue;
        if (!matches(r, q))
            continue;
        sprintf(line, "%s   %s   -   %s", r->bundle ? "> [Run]" : "  [Ref]", r->id, r->title);
        pos = SendMessage(index_box, LB_ADDSTRING, 0, (LPARAM)line);
        if (pos < 0)
            break;
        SendMessage(index_box, LB_SETITEMDATA, pos, i);
        if (i == selected)
            sel = pos;
        n++;
        if (r->bundle)
            available_count++;
    }
    if (n)
        SendMessage(index_box, LB_SETCURSEL, sel, 0);
    SendMessage(index_box, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(index_box, NULL, TRUE);
    sprintf(title, "Software library - %d %s, %d runnable", n, n == 1 ? "entry" : "entries",
            available_count);
    SetWindowText(browser, title);
    selection();
}
static void resize_browser(int w, int h)
{
    int split = w * 43 / 100;
    HDC dc = GetDC(browser);
    RECT size = {0, 0, 0, 0};
    HGDIOBJ font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    DrawText(dc, "Search", -1, &size, DT_SINGLELINE | DT_CALCRECT);
    SelectObject(dc, font);
    ReleaseDC(browser, dc);
    put(search_label, 12, 16, size.right + 6, 20);
    put(query, 20 + size.right, 12, split - 86 - size.right, 24);
    put(clear_query, split - 62, 11, 60, 25);
    put(category, split + 6, 12, w - split - 157, 180);
    put(live, w - 141, 12, 137, 24);
    put(index_box, 12, 46, split - 14, h - 96);
    put(work_title, split + 6, 46, w - split - 18, 23);
    put(details, split + 6, 69, w - split - 18, h - 119);
    put(summary, 12, h - 39, w - 375, 32);
    put(debug_play, w - 363, h - 39, 105, 28);
    put(listing, w - 252, h - 39, 110, 28);
    put(play, w - 134, h - 39, 122, 28);
}
static void open_browser(void)
{
    if (!browser) {
        RECT r;
        int i;
        browser = view("Software library", 836, 506);
        if (!browser)
            return;
        view_attach(browser, V_LIBRARY);
        search_label = child(browser, "STATIC", "&Search", SS_LEFT, 0);
        query = child(browser, "EDIT", "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, QUERY);
        SendMessage(query, EM_LIMITTEXT, 95, 0);
        clear_query = button_box(browser, "&Clear", CLEAR_QUERY);
        category =
            child(browser, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, CATEGORY);
        SendMessage(category, CB_ADDSTRING, 0, (LPARAM) "All categories");
        for (i = 0; i < 5; i++)
            SendMessage(category, CB_ADDSTRING, 0, (LPARAM)categories[i]);
        SendMessage(category, CB_SETCURSEL, 0, 0);
        live = child(browser, "BUTTON", "&Available to run", BS_AUTOCHECKBOX | WS_TABSTOP, LIVE);
        index_box = child(browser, "LISTBOX", "",
                          LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                              WS_TABSTOP,
                          INDEX);
        SendMessage(index_box, LB_SETHORIZONTALEXTENT, 410, 0);
        work_title = child(browser, "STATIC", "",
                           SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);
        details = child(browser, "EDIT", "",
                        WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_TABSTOP, DETAILS);
        SendMessage(details, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));
        summary = label_box(browser, "");
        listing = button_box(browser, "&Listing...", LISTING);
        debug_play = button_box(browser, "&Debug", DEBUG_PLAY);
        play = button_box(browser, "&Run example", PLAY);
        GetClientRect(browser, &r);
        resize_browser(r.right, r.bottom);
        filter();
    } else
        selection();
    ShowWindow(browser, view_show(V_LIBRARY));
    SetForegroundWindow(browser);
    SetFocus(query);
    SendMessage(query, EM_SETSEL, 0, -1);
}

/* Listings stay in UTF-8. Transliterate only the page currently being read.
   Page boundaries fall at line breaks so a Cyrillic character cannot split. */
const char *roman(unsigned index)
{
    static const char *names[] = {"A",  "B",  "V",  "G",    "D",  "E", "Zh", "Z", "I",  "Y", "K",
                                  "L",  "M",  "N",  "O",    "P",  "R", "S",  "T", "U",  "F", "Kh",
                                  "Ts", "Ch", "Sh", "Shch", "\"", "Y", "'",  "E", "Yu", "Ya"};
    return names[index & 31];
}
static const char *source_text(int id)
{
    return id == WORKS ? translator_text : catalog[id].bundle->listing;
}
static int line_count;
static Search listing_find = {"Find in listing",
                              "&Text in transliterated source",
                              "F3 repeats. Shift+F3 searches backwards.",
                              NULL,
                              NULL,
                              0,
                              0,
                              ""};
static int listing_text(int page, char *text)
{
    const Bundle *b = view_id == WORKS ? NULL : catalog[view_id].bundle;
    const char *p = starts[page], *end = starts[page + 1];
    char *at = text;
    int header_len;
    if (!b)
        at += sprintf(at, "Era translator\r\nAddress and word in octal\r\n\r\n");
    else
        at += sprintf(
            at, "Input  %s\r\nExpected  %s\r\n%s\r\n", b->inputs, b->expected,
            catalog[view_id].category == 0 ? "Direct listing at 1200. Magnetic run at 0600." : "");
    header_len = at - text;
    while (p < end) {
        unsigned c = (unsigned char)*p++;
        if (c < 128) {
            if (c == '\n')
                *at++ = '\r';
            *at++ = c;
        } else {
            const char *s;
            c = ((c & 31) << 6) | (*p++ & 63);
            s = roman(c - 0x410);
            *at++ = c >= 0x430 ? tolower((unsigned char)*s) : *s;
            while (*++s)
                *at++ = *s;
        }
    }
    *at = 0;
    return header_len;
}
static void source_position(void)
{
    char caption[128];
    int row = SendMessage(editor, EM_LINEFROMCHAR, -1, 0) - 3;
    int line = min(line_count, page_base + max(0, row));
    sprintf(caption, "%s  |  Page %d of %d  |  Line %d of %d",
            view_id == WORKS ? "translator" : catalog[view_id].id, shown_page + 1, pages, line,
            line_count);
    change(position, caption);
}
static void read_listing(void)
{
    char text[24000];
    const char *p = source_text(view_id);
    last_line = 0;
    page_base = 1;
    while (p < starts[shown_page])
        if (*p++ == '\n')
            page_base++;
    listing_text(shown_page, text);
    SetWindowText(editor, text);
    source_position();
    enabled(prev_page, shown_page > 0);
    enabled(next_page, shown_page + 1 < pages);
}
static void manual_source(void)
{
    if (linked) {
        linked = 0;
        SendMessage(link_pc, BM_SETCHECK, 0, 0);
        change(reader, "Listing - transliterated");
        change(mapping, "Follow PC resumes tracking.");
    }
}
static void source_select(int page, int pos, int len)
{
    manual_source();
    if (page != shown_page) {
        shown_page = page;
        read_listing();
    }
    SetFocus(editor);
    SendMessage(editor, EM_SETSEL, pos, pos + len);
    SendMessage(editor, EM_SCROLLCARET, 0, 0);
    source_position();
}
static const char *valid_line(const Search *q)
{
    unsigned long n = strtoul(q->value, NULL, 10);
    return strspn(q->value, "0123456789") == strlen(q->value) && n && n <= (unsigned)line_count
               ? NULL
               : "Enter a source line number within this listing.";
}
static void source_jump(int n)
{
    const char *p = source_text(view_id);
    int page = 0, offset, number = n;
    if (n < 1 || n > line_count)
        return;
    while (--n)
        p = strchr(p, '\n') + 1;
    while (page + 1 < pages && p >= starts[page + 1])
        page++;
    if (page != shown_page) {
        shown_page = page;
        read_listing();
    }
    offset = SendMessage(editor, EM_LINEINDEX, number - page_base + 3, 0);
    if (offset < 0)
        return;
    source_select(page, offset, SendMessage(editor, EM_LINELENGTH, offset, 0));
}
static int source_find(const char *value, int reverse)
{
    char text[24000];
    int i, len = strlen(value);
    DWORD sel = SendMessage(editor, EM_GETSEL, 0, 0);
    int start = reverse ? LOWORD(sel) : HIWORD(sel);
    if (!len)
        return 0;
    for (i = 0; i <= pages; i++) {
        int page = (shown_page + pages + (reverse ? -i : i)) % pages;
        int pos = listing_text(page, text), hit = -1;
        for (; text[pos]; pos++) {
            if (page == shown_page &&
                ((reverse ? pos + len <= start : pos >= start) == (i == pages)))
                continue;
            if (!strnicmp(text + pos, value, len)) {
                hit = pos;
                if (!reverse)
                    break;
            }
        }
        if (hit >= 0) {
            source_select(page, hit, len);
            return 1;
        }
    }
    change(mapping, "Text not found in this listing.");
    return 0;
}
static void source_command(int id, int reverse)
{
    if (id == GOTO_SOURCE) {
        char hint[80];
        Search q = {"Go to source line", "&Line number", NULL, NULL, valid_line, 0, 1, ""};
        sprintf(hint, "Source lines 1 to %d. Page headings are excluded.", line_count);
        q.hint = hint;
        sprintf(q.value, "%d",
                min(line_count,
                    page_base + max(0, (int)SendMessage(editor, EM_LINEFROMCHAR, -1, 0) - 3)));
        if (request_search(reader, &q))
            source_jump(atoi(q.value));
    } else {
        if ((id == FIND_SOURCE || !listing_find.value[0]) && !request_search(reader, &listing_find))
            return;
        manual_source();
        if (source_find(listing_find.value, reverse))
            change(mapping, "F3 next    Shift+F3 previous");
    }
}
static int export_listing(FILE *out)
{
    const char *s = source_text(view_id);
    return fwrite(s, 1, strlen(s), out) == strlen(s);
}
static HWND copy_button, save_button;
static void resize_reader(int w, int h)
{
    put(link_pc, 8, 5, 120, 24);
    put(line_break, 134, 5, 154, 24);
    put(find_source, 296, 5, 66, 24);
    put(goto_source, 368, 5, 70, 24);
    put(mapping, 446, 6, w - 452, 28);
    put(editor, 8, 34, w - 16, h - 81);
    put(position, 10, h - 37, w - 370, 31);
    put(prev_page, w - 356, h - 39, 72, 29);
    put(next_page, w - 278, h - 39, 64, 29);
    put(copy_button, w - 208, h - 39, 64, 29);
    put(save_button, w - 138, h - 39, 130, 29);
}
static void open_listing(int id)
{
    const char *p;
    RECT r;
    if (id < 0 || id > WORKS || (id < WORKS && !catalog[id].bundle))
        return;
    if (!reader) {
        reader = view("Listing - transliterated", 820, 560);
        if (!reader)
            return;
        view_attach(reader, V_LISTING);
        editor = child(reader, "EDIT", "",
                       ES_READONLY | ES_MULTILINE | ES_AUTOHSCROLL | WS_BORDER | WS_HSCROLL |
                           WS_VSCROLL | WS_TABSTOP | ES_NOHIDESEL,
                       0);
        SendMessage(editor, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), TRUE);
        link_pc = child(reader, "BUTTON", "&Follow PC", BS_AUTOCHECKBOX | WS_TABSTOP, LINK_PC);
        line_break = button_box(reader, "Toggle &breakpoint", LINE_BREAK);
        SendMessage(editor, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));
        find_source = button_box(reader, "F&ind...", FIND_SOURCE);
        goto_source = button_box(reader, "&Line...", GOTO_SOURCE);
        mapping = label_box(reader, "");
        position = label_box(reader, "");
        prev_page = button_box(reader, "&Previous", PREV);
        next_page = button_box(reader, "&Next", NEXT);
        copy_button = button_box(reader, "&Copy", COPY);
        save_button = button_box(reader, "&Export UTF-8...", EXPORT);
        GetClientRect(reader, &r);
        resize_reader(r.right, r.bottom);
    }
    linked = 0;
    SendMessage(link_pc, BM_SETCHECK, 0, 0);
    enabled(link_pc, example.active);
    enabled(line_break, example.active);
    change(mapping, example.active ? "Select a mapped line for a breakpoint."
                                   : "ASCII preview    |    Export original UTF-8");
    SetWindowText(reader, "Listing - transliterated");
    view_id = id;
    line_count = 0;
    pages = shown_page = 0;
    p = source_text(id);
    while (*p) {
        const char *start = p;
        starts[pages++] = p;
        do {
            const char *line = strchr(p, '\n');
            line_count++;
            p = line ? line + 1 : p + strlen(p);
        } while (*p && p - start < 7000);
    }
    starts[pages] = p;
    read_listing();
    ShowWindow(reader, view_show(V_LISTING));
    SetForegroundWindow(reader);
    SetFocus(editor);
}

static void follow_line(void)
{
    int id = example.translating ? WORKS : example.id;
    int pc = dbg->current.tacts ? dbg->current.pc : run.cpu.pc;
    int line = map_line(id, pc), page = 0, offset;
    const char *p;
    char label[144];
    if (id != view_id) {
        open_listing(id);
        linked = 1;
        SendMessage(link_pc, BM_SETCHECK, 1, 0);
    }
    if (line == last_line)
        return;
    last_line = line;
    if (line < 0) {
        change(mapping, line == -2 ? "Several lines share this address."
                                   : "No source for this loaded word.");
        change(reader,
               line == -2 ? "Listing - ambiguous address" : "Listing - no matching loaded word");
        SendMessage(editor, EM_SETSEL, 0, 0);
        return;
    }
    p = source_text(id);
    for (offset = 1; offset < line; offset++)
        p = strchr(p, '\n') + 1;
    while (page + 1 < pages && p >= starts[page + 1])
        page++;
    if (page != shown_page) {
        shown_page = page;
        read_listing();
        last_line = line;
    }
    sprintf(label, "Listing - PC %04o   Loaded %06o   Line %d%s", pc, run.cpu.drum[pc], line,
            id < WORKS && catalog[id].category == 0 ? "   (relocated)" : "");
    change(reader, label);
    change(mapping,
           debug_match(pc, 0) ? "Execution breakpoint at PC" : "Following the loaded instruction");
    offset = SendMessage(editor, EM_LINEINDEX, line - page_base + 3, 0);
    if (offset >= 0) {
        SendMessage(editor, EM_SETSEL, offset,
                    offset + SendMessage(editor, EM_LINELENGTH, offset, 0));
        SendMessage(editor, EM_SCROLLCARET, 0, 0);
    }
}
void debug_listing(void)
{
    if (!example.active || example.id >= WORKS)
        return;
    open_listing(example.translating ? WORKS : example.id);
    if (!reader)
        return;
    linked = 1;
    SendMessage(link_pc, BM_SETCHECK, 1, 0);
    follow_line();
}
static void toggle_line(void)
{
    const Mapping *p;
    int line = page_base + SendMessage(editor, EM_LINEFROMCHAR, -1, 0) - 3;
    char text[100];
    for (p = maps[view_id]; p && p->line; p++)
        if ((int)p->line == line) {
            if (!debug_break(p->addr, p->addr, 0))
                break;
            sprintf(text, "Listing - Execute breakpoint %s at %04o",
                    debug_match(p->addr, 0) ? "on" : "off", p->addr);
            SetWindowText(reader, text);
            change(mapping, text + 10);
            debugger(0);
            return;
        }
    MessageBox(reader, "Select a mapped instruction. Up to 128 breakpoints can be active.",
               "Listing", MB_OK);
}
static int suggested(void)
{
    if (!example.started)
        return INITIAL;
    if (!run.cpu.stop)
        return STOP_KEY;
    if (example.id < WORKS || !example.loaded)
        return RUN;
    if (example.id == LOOP_LESSON && run.cpu.pc == 0022 && run.cpu.drum[0203])
        return RUN;
    return STEP;
}

static void lesson_text(char *s)
{
    static const char *add[] = {"Copy the first number from 0200 into S. Look for lamp 1.",
                                "Add the second number at 0202. Lamps 1 and 2 will show 3.",
                                "Store the sum at 0204. S keeps its copy.",
                                "Print S. The printer will show 000000000003.",
                                "Stop. Use the inspection switches to find the stored sum."};
    static const char *loop[] = {
        "Set up four repeats after the first pass.",
        "Load the last number from 0202 into S.",
        "Add 1 from 0200 to S.",
        "Store the new number at 0202.",
        "Add the sum so far from 0204.",
        "Store the new sum at 0204.",
        "Jump to 0022 if another pass remains. Otherwise continue to print.",
        "Print the sum as an octal number.",
        "Stop. Compare the sum on paper with the lamp display."};
    struct ural1 *m = &run.cpu;
    int addition = example.id == ADD_LESSON;
    unsigned n = m->drum[0203], sum = m->drum[0205];
    if (!example.started)
        strcpy(s, addition ? "Load the punched tape onto the drum with Initial start (Shift+F5). "
                             "Then step through five instructions to add 1 and 2."
                           : "Load the tape with Initial start (Shift+F5). Step through the first "
                             "pass, then run to add the numbers 1 through 5.");
    else if (!example.loaded)
        strcpy(s, "Copying the tape to the drum. At the first halt, use Step (F7) to execute the "
                  "next command.");
    else if (!m->stop)
        sprintf(
            s,
            "Running. Last number %u    Stored sum %u    Stop with F6 to inspect the next command.",
            n, sum);
    else if (example.outcome == VERIFIED) {
        if (addition)
            strcpy(s, m->control_address == 04204
                          ? "The control register shows 0204. Lamps 1 and 2 are on. Their values "
                            "add up to 3, matching the paper."
                          : "Paper shows 000000000003. Set only switches 12, 8 and 3 along the "
                            "bottom right to inspect the sum at 4204.");
        else
            strcpy(s, "Paper shows 000000000017. Octal 17 is one eight and seven ones, or 15. The "
                      "five passes added 1 + 2 + 3 + 4 + 5.");
    } else if (m->pc >= 0021 && m->pc <= (addition ? 0025 : 0031)) {
        const char *line = addition ? add[m->pc - 0021] : loop[m->pc - 0021];
        if (!addition && n && m->pc == 0022)
            line = "Another pass begins. Run (F5) to finish, or use F7 to keep stepping.";
        sprintf(s,
                "Next %04o  %06o   %s\r\nS = %u    Drum 0202 = %u    Sum at 0204 = %u  (decimal)",
                m->pc, m->command, line, (unsigned)m->s, n, sum);
    } else
        strcpy(s, "Step to finish this instruction.");
}
static void refresh_guide(void)
{
    char title[200], s[520];
    int id = example.id, lesson = id >= WORKS, active = example.outcome == ACTIVE;
    int action = suggested();
    const Work *row = lesson ? NULL : catalog + id;
    if (lesson) {
        sprintf(title, "%s    |    %s", lesson_names[id - ADD_LESSON],
                active ? (!example.started             ? "Ready"
                          : run.cpu.stop == URAL1_HALT ? "Expected halt - step or run"
                                                       : reason())
                       : outcomes[example.outcome]);
        lesson_text(s);
    } else {
        const Bundle *b = row->bundle;
        unsigned limit = example.translating ? b->translation : b->tacts;
        sprintf(title, "%s    |    %s    |    %u / %u tacts", row->title,
                active ? (run.cpu.stop          ? "Paused"
                          : example.translating ? "Translating"
                                                : "Executing")
                       : outcomes[example.outcome],
                example.tacts, limit);
        if (active)
            sprintf(s, "%s%s   %s", example.translated ? "Recording verified. " : "",
                    example.translating ? "Recording on blank tape."
                                        : "Reading the punched loader and magnetic tape.",
                    run.cpu.stop ? "F5 resumes. F8 advances one tact."
                                 : "F6 pauses. Choose a speed under Machine.");
        else if (example.outcome == VERIFIED) {
            const char *result = row->result;
            sprintf(s, "%s%s   Printed lines  %u.\r\n%s%s",
                    example.translated ? "Recording verified. " : "", example.detail, example.lines,
                    !strcmp(row->id, "lib-sincos") ? "EMURAL differs. " : "", result);
        }
    }
    if (!active && example.outcome != VERIFIED)
        strcpy(s, example.detail);
    {
        char caption[200];
        sprintf(caption, "Ural-1 - %s - %s",
                active ? (!example.started ? "Ready"
                          : run.cpu.stop   ? "Paused"
                                           : "Running")
                       : outcomes[example.outcome],
                lesson ? lesson_names[id - ADD_LESSON] : row->id);
        change(desk_window, caption);
    }
    change(heading, title);
    change(body, s);
    change(primary, action == INITIAL ? "Load"
                    : action == STEP  ? "Step"
                    : action == RUN   ? "Run"
                                      : "Pause");
    change(secondary, lesson ? (action == RUN ? "Step" : "Run") : "One tact");
    change(more, lesson ? (id == ADD_LESSON ? "Next lesson" : "Addition") : "Listing");
    enabled(primary, active);
    enabled(secondary, active && example.started && run.cpu.stop && (!lesson || example.loaded));
    enabled(cancel_job, active);
}
static void layout_guide(int w, int h)
{
    HWND controls[7];
    int i, unit = (w - 20) / 8;
    controls[0] = primary;
    controls[1] = secondary;
    controls[2] = restart;
    controls[3] = cancel_job;
    controls[4] = paper_button;
    controls[5] = more;
    controls[6] = return_key;
    put(heading, 12, 5, w - 24, 18);
    put(body, 12, 25, w - 24, h - 61);
    for (i = 0; i < 7; i++)
        put(controls[i], 10 + unit * i, h - 33, (i == 6 ? 2 : 1) * unit - 4, 27);
}
void library_layout(int width, int y, int h)
{
    if (guide && example.active) {
        put(guide, 0, y, width, h);
        layout_guide(width, h);
    }
}
static void create_guide(void)
{
    if (guide)
        return;
    guide = view("", 0, 0);
    if (!guide)
        return;
    heading = label_box(guide, "");
    body = label_box(guide, "");
    primary = button_box(guide, "Load", PRIMARY);
    secondary = button_box(guide, "Run", SECONDARY);
    restart = button_box(guide, "Restart", RESTART);
    cancel_job = button_box(guide, "Cancel", CANCEL_JOB);
    paper_button = button_box(guide, "Printer", PAPER);
    more = button_box(guide, "Listing", LISTING);
    return_key = button_box(guide, "Return to console", BACK);
}
static int can_enter(void) { return run.cpu.stop && !run.cpu.device && !run.erase; }
static void start(int id)
{
    if (!example.active && !can_enter()) {
        MessageBox(desk_window, "Stop the machine and finish any transfer or erase first.",
                   "Ural-1", MB_OK);
        return;
    }
    if (example.active && !paper_confirm())
        return;
    create_guide();
    if (!guide || !begin_example(id, GetTickCount()))
        return;
    if (browser)
        ShowWindow(browser, SW_HIDE);
    if (reader)
        ShowWindow(reader, SW_HIDE);
    ShowWindow(guide, SW_SHOW);
    SetForegroundWindow(desk_window);
    SetFocus(desk_window);
    SendMessage(desk_window, WM_SIZE, 0, 0);
    library_update();
}
void library_command(int id)
{
    if (id == BACK) {
        if (!example.active || !paper_confirm())
            return;
        if (reader)
            ShowWindow(reader, SW_HIDE);
        ShowWindow(guide, SW_HIDE);
        end_example(GetTickCount());
        document_title();
        SendMessage(desk_window, WM_SIZE, 0, 0);
        SetFocus(desk_window);
    } else if (id == CANCEL_JOB)
        cancel_example();
    else if (id == RESTART && example.active)
        start(example.id);
    else if (!example.active) {
        if (id == LIBRARY)
            open_browser();
        else if (id == LESSONS || id == LESSON2)
            start(id == LESSONS ? ADD_LESSON : LOOP_LESSON);
    }
}
void library_update(void)
{
    if (browser && IsWindowVisible(browser)) {
        enabled(play, selected >= 0 && catalog[selected].bundle && can_enter());
        enabled(debug_play, IsWindowEnabled(play));
        change(summary, library_status());
    }
    if (reader && IsWindowVisible(reader)) {
        if (example.active && linked)
            follow_line();
        source_position();
    }
    if (example.active && guide)
        refresh_guide();
}
static void surround(HDC dc, RECT r)
{
    InflateRect(&r, 3, 3);
    FrameRect(dc, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
}
int recommended_control(void)
{
    int i;
    if (!example.active)
        return -1;
    if (example.outcome == ACTIVE)
        return suggested();
    if (example.outcome == VERIFIED && example.id == ADD_LESSON)
        for (i = 0; i < 12; i++)
            if ((run.cpu.control_address ^ 04204) & (1 << i))
                return INSPECT + i;
    return -1;
}
void guide_cue(HDC dc)
{
    RECT r;
    int i;
    int target = recommended_control();
    if (!example.active)
        return;
    if (target >= 0) {
        POINT marker[3];
        HGDIOBJ old;
        int x, y;
        r = hits[target];
        surround(dc, r);
        InflateRect(&r, 5, 5);
        FrameRect(dc, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
        x = (r.left + r.right) / 2;
        y = r.top - 2;
        marker[0].x = x - 4;
        marker[1].x = x + 4;
        marker[2].x = x;
        marker[0].y = marker[1].y = y - 6;
        marker[2].y = y;
        old = SelectObject(dc, GetSysColorBrush(COLOR_HIGHLIGHT));
        Polygon(dc, marker, 3);
        SelectObject(dc, old);
    }
    if (example.id < WORKS) {
        if (example.outcome == VERIFIED) {
            UnionRect(&r, lenses + PC, lenses + COMMAND - 1);
            surround(dc, r);
        }
        return;
    }
    if (example.outcome == VERIFIED && example.id == ADD_LESSON) {
        for (i = 0; i < 12; i++)
            if ((run.cpu.control_address ^ 04204) & (1 << i))
                surround(dc, hits[INSPECT + i]);
        UnionRect(&r, lenses + CONTROL, lenses + CONTROL + 1);
        surround(dc, r);
    } else if (example.outcome == ACTIVE) {

        if (example.loaded) {
            UnionRect(&r, lenses + SUM, lenses + SUM + 3);
            surround(dc, r);
            UnionRect(&r, lenses + COMMAND, lenses + COMMAND + 17);
            surround(dc, r);
        }
    }
}
static LRESULT CALLBACK view_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    int id = LOWORD(wp);
    switch (msg) {
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp == heading || (HWND)lp == work_title) {
            SetTextColor((HDC)wp, GetSysColor(COLOR_HIGHLIGHTTEXT));
            SetBkColor((HDC)wp, GetSysColor(COLOR_HIGHLIGHT));
            return (LRESULT)GetSysColorBrush(COLOR_HIGHLIGHT);
        }
        break;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = 600;
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = 300;
        return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED)
            return 0;
        if (w == browser && play)
            resize_browser(LOWORD(lp), HIWORD(lp));
        else if (w == reader && save_button)
            resize_reader(LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_CLOSE:
        if (w == guide)
            SendMessage(desk_window, WM_COMMAND, BACK, 0);
        else
            ShowWindow(w, SW_HIDE);
        return 0;
    case WM_COMMAND:
        if (id == IDCANCEL) {
            SendMessage(w, WM_CLOSE, 0, 0);
            return 0;
        }
        if (w == browser) {
            if (!play)
                return 0;
            if (id == CLEAR_QUERY) {
                SetWindowText(query, "");
                SetFocus(query);
                return 0;
            }
            if ((id == QUERY && HIWORD(wp) == EN_CHANGE) ||
                (id == CATEGORY && HIWORD(wp) == CBN_SELCHANGE) || id == LIVE)
                filter();
            else if (id == INDEX && HIWORD(wp) == LBN_SELCHANGE)
                selection();
            else if (id == DEBUG_PLAY && IsWindowEnabled(play)) {
                start(selected);
                if (example.active) {
                    action(STOP_KEY, GetTickCount());
                    library_update();
                    debugger(1);
                }
            } else if (id == LISTING)
                open_listing(selected);
            else if ((id == PLAY || id == IDOK || (id == INDEX && HIWORD(wp) == LBN_DBLCLK)) &&
                     IsWindowEnabled(play))
                start(selected);
        } else if (w == reader) {
            if (id == FIND_SOURCE || id == GOTO_SOURCE)
                source_command(id, 0);
            if (id == LINE_BREAK)
                toggle_line();
            if (id == LINK_PC || id == PREV || id == NEXT) {
                linked = id == LINK_PC && SendMessage(link_pc, BM_GETCHECK, 0, 0);
                if (linked) {
                    last_line = 0;
                    follow_line();
                } else {
                    SendMessage(link_pc, BM_SETCHECK, 0, 0);
                    change(mapping, example.active ? "Select a mapped line for a breakpoint."
                                                   : "ASCII preview    |    Export original UTF-8");
                    SetWindowText(reader, "Listing - transliterated");
                }
            }
            if (id == PREV && shown_page > 0) {
                shown_page--;
                read_listing();
            }
            if (id == NEXT && shown_page + 1 < pages) {
                shown_page++;
                read_listing();
            }
            if (id == COPY) {
                DWORD range = SendMessage(editor, EM_GETSEL, 0, 0);
                if (LOWORD(range) == HIWORD(range))
                    SendMessage(editor, EM_SETSEL, 0, -1);
                SendMessage(editor, WM_COPY, 0, 0);
            }
            if (id == EXPORT) {
                char name[MAX_PATH];
                sprintf(name, "%s.txt", view_id == WORKS ? "translator" : catalog[view_id].id);
                if (choose_file(reader, name, 2, 1))
                    save_file(reader, name, export_listing);
            }
        } else if (w == guide) {
            if (id == LISTING) {
                if (example.id < WORKS)
                    debug_listing();
                else
                    start(example.id == ADD_LESSON ? LOOP_LESSON : ADD_LESSON);
            } else {
                if (id == PRIMARY)
                    id = suggested();
                if (id == SECONDARY)
                    id = example.id < WORKS ? TACT : suggested() == RUN ? STEP : RUN;
                SendMessage(desk_window, WM_COMMAND, id, 0);
                SetFocus(desk_window);
            }
        }
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
int library_message(MSG *msg)
{
    HWND owner = GetParent(msg->hwnd);
    if (reader && (msg->hwnd == reader || owner == reader)) {
        int ctrl = GetKeyState(VK_CONTROL) < 0;
        if (msg->message == WM_KEYDOWN) {
            int key = msg->wParam;
            if ((ctrl && (key == 'F' || key == 'G')) || key == VK_F3) {
                source_command(key == VK_F3 ? 0
                               : key == 'G' ? GOTO_SOURCE
                                            : FIND_SOURCE,
                               GetKeyState(VK_SHIFT) < 0);
                return 1;
            }
            if (ctrl && key == 'C') {
                SendMessage(reader, WM_COMMAND, COPY, 0);
                return 1;
            }
            if (msg->hwnd == editor && key >= VK_PRIOR && key <= VK_DOWN)
                manual_source();
        }
        if ((msg->message == WM_LBUTTONDOWN || msg->message == WM_NCLBUTTONDOWN ||
             msg->message == 0x020A) &&
            msg->hwnd == editor)
            manual_source();
        return IsDialogMessage(reader, msg);
    }
    if (browser && (msg->hwnd == browser || owner == browser)) {
        if (msg->message == WM_KEYDOWN && msg->wParam == 'F' && GetKeyState(VK_CONTROL) < 0) {
            SetFocus(query);
            SendMessage(query, EM_SETSEL, 0, -1);
            return 1;
        }
        if (msg->message == WM_KEYDOWN && msg->wParam == VK_RETURN &&
            (msg->hwnd == query || msg->hwnd == index_box)) {
            SendMessage(browser, WM_COMMAND, PLAY, 0);
            return 1;
        }
        return IsDialogMessage(browser, msg);
    }
    return guide && owner == guide && IsDialogMessage(guide, msg);
}
