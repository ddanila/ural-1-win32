#include "session.h"

/* Topic numbers 0..VIEW_COUNT-1 follow the existing window registrations.
   The remaining rows use the same IDs as the console hit maps. */
enum { FIND = 51, ITEMS, DETAIL, NOTES, COUNT_LABEL, LOCATE };
static const struct {
    const char *title, *body;
    int sample;
} topics[] = {
    {"Start here - Division",
     "Press Shift+F5 with Division mounted. Look for 320000000000 on the printer and a halt at "
     "0016. F5 runs, F6 stops, F7 steps and F8 advances one tact.\r\n\r\nTab selects a control. "
     "Ctrl+Tab changes groups. Space operates the selection. Right-click or Shift+F10 opens its "
     "menu. F2 toggles the magnifier. Zoom with the wheel or + and -. Press 0 to fit.",
     INITIAL},
    {"Printer and paper",
     "Ctrl+P opens the roll. The arrow marks the newest line. [P] and three bars mark perforation. "
     "Select text or scroll to pause following. The footer counts new lines. View > Last page "
     "resumes it. Ctrl+F finds text, F3 repeats, Shift+F3 searches backwards and Ctrl+G opens a "
     "page.\r\n\r\nCopy takes the selection or "
     "current page. Save all writes the entire roll including pending lines. Tear off clears it.",
     PRINT_SUM},
    {"Tape drives",
     "Ctrl+O opens punched tape. The schematic shows travel and progress. Two bars mean paused, a "
     "dot means recording and a padlock means protected. Stop with F6 "
     "before changing tapes. Finish a transfer or use Ctrl+R to abandon it.\r\n\r\nChoose File > "
     "New blank magnetic tape, then Programs > Magnetic recording. Load with Shift+F5, save with "
     "Ctrl+S, reopen the recording and load Magnetic playback.",
     MAG_LOCK},
    {"Library and tutorials",
     "Ctrl+F searches titles, IDs and sources. All words must match. [Run] marks 16 programs. "
     "Enter runs "
     "a selection. Debug starts paused. Listing opens the source.\r\n\r\nPrograms > Tutorials "
     "guides Addition and Loop. Follow the highlighted controls. Return to console restores your "
     "machine, tapes and paper.",
     STEP},
    {"Program listings",
     "Ctrl+F searches all pages. F3 repeats, Shift+F3 goes back. Ctrl+G jumps to a source line. "
     "Ctrl+C copies the selection or page. Export saves the original UTF-8 "
     "listing.\r\n\r\nManual navigation pauses Follow PC. Select a mapped line to toggle an "
     "address "
     "breakpoint.",
     CONTROLS + PC},
    {"Debugger and trace",
     "Ctrl+F searches Drum or Trace. F3 repeats, Shift+F3 goes back. Ctrl+Up or Down finds changed "
     "words. Right-click a row or press Shift+F10. F9 toggles execution stops. "
     "Write accepts a range such as 0204-0205.\r\n\r\nSelect a Trace row to compare registers. "
     "Highlighted digits changed in this instruction. Ticks show which bits changed, high bit "
     "first. Flags use hexadecimal.",
     CONTROLS + SUM},
    {"Power and stopwatch",
     "Use Machine > Power off to practice startup. Switch on mains, then heaters. Wait for bias "
     "before turning on the anode. Restore power bypasses the wait.\r\n\r\nThe right clock knob "
     "starts or stops the stopwatch, then clears it. The left resets immediately.",
     POWER},
    {"Sessions and recovery",
     "F6 stops. Ctrl+Shift+S saves a session, Ctrl+Shift+O opens one. * marks changes. File > Save "
     "session as creates a copy. Use Save As for a restored magnetic tape.\r\n\r\nIf the "
     "printer fills, save all paper before tearing off. Esc dismisses an alert. View > Reset "
     "layout brings windows back on screen.",
     STOP_KEY},
    {"Keyboard entry",
     "While stopped, Ctrl+K types a command and Ctrl+N types a number. Use 0-7, arrows, Backspace "
     "and Delete. Use + or - for the number sign. Blank columns are zero. Enter transfers, Esc "
     "cancels. Ctrl+C copies the draft. Ctrl+V fills it with one octal value.\r\n\r\nSelect one "
     "octal digit per column, left to right. The left bank enters "
     "commands and the "
     "right enters numbers. The upper side key releases the bank and the lower transfers it. Try "
     "221345 on the command bank, transfer, then F7.",
     ENTER_LEFT},
    {"Magnifier and zoom",
     "Press F2 and point at a caption to see an enlarged drawing. The magnifier follows the "
     "pointer without blocking clicks. Use the wheel to zoom around the pointer or press 1 for "
     "actual size. Press 0 to fit the desk.",
     DIAL1},
    {"Workspace arrangements",
     "View > Workspace places the console beside the printer and tape drives (Operator) or "
     "the debugger (Research). You need 1024 x 640 usable pixels. Rearrange restores the tiles. "
     "Ctrl+1 restores floating windows. Ctrl+2 selects Operator and Ctrl+3 Research.\r\n\r\nView > "
     "Instrument detail uses spare space in fit mode. Right-click a control or lamp to pin its "
     "detail. Right-click again to unpin.",
     PRINT_SUM},
    {"Hints and lessons",
     "View > Control hints shows English explanations after a short hover. F2 hides hints "
     "while magnifying. During a lesson choose View > Show recommended control to find the "
     "highlighted key. F7 reports the last completed instruction on the operator desk.",
     STEP},
    {"Mechanical sounds",
     "View > Mechanical sounds enables synthesized switches, relays, tape motion and printing. "
     "These effects are illustrative. With no compatible wave output device the machine runs "
     "silently.",
     RUN}};
#define TOPICS ((int)(sizeof topics / sizeof topics[0]))
#define TOTAL (TOPICS + CONTROLS + LAMPS)
static int selected;
static const char *inscription(int id)
{
    static const char *controls[] = {"+",
                                     "-",
                                     "ВЗ",
                                     "И",
                                     "ВЗ",
                                     "И",
                                     "СЕТЬ ВКЛЮЧЕНО",
                                     "СЕТЬ ВЫКЛЮЧЕНО",
                                     "НАКАЛ-СМЕЩЕНИЕ ВКЛЮЧЕНО",
                                     "НАКАЛ-СМЕЩЕНИЕ ВЫКЛЮЧЕНО",
                                     "АНОД ВКЛЮЧЕНО",
                                     "АНОД ВЫКЛЮЧЕНО",
                                     "БЛОКИРОВКА ЗАПИСИ",
                                     "СТИРАНИЕ",
                                     "МАГНИТНАЯ ЛЕНТА ОСТАНОВКА",
                                     "МАГНИТНАЯ ЛЕНТА БЛОКИРОВКА ЗАПИСИ",
                                     "ПЕРФОЛЕНТА ОСТАНОВКА",
                                     "НАЧАЛЬНЫЙ ПУСК",
                                     "НАЧАЛЬНЫЙ СБРОС",
                                     "ОСТАНОВКА",
                                     "ПУСК",
                                     "ОДНОТАКТНЫЙ РЕЖИМ",
                                     "ПРОПУСК ТАКТА",
                                     "МНОГОКРАТНАЯ ВЫДАЧА",
                                     "БЛОКИРОВКА СБРОСА РЕГИСТРА КОМАНД",
                                     "ОСТАНОВКА ПО АДРЕСУ"};
    static const char *right[] = {"БЛОКИРОВКА φ",
                                  "СБРОС φ",
                                  "ОСТАНОВКА ПО φ",
                                  "СТИРАНИЕ",
                                  "ПЕЧАТЬ ПРОГРАММЫ I РЕЖИМ",
                                  "ПЕЧАТЬ ПРОГРАММЫ II РЕЖИМ",
                                  "ВОСЬМЕРИЧНАЯ ДЕСЯТИЧНАЯ",
                                  "ПЕЧАТЬ СОДЕРЖИМОГО СУММАТОРА"};
    static const char *modes[] = {"φ",
                                  "ω",
                                  "ЗАПИСЬ ВОСПРОИЗВЕДЕНИЯ С НМЛ",
                                  "СЧИТЫВАНИЕ С НПЛ",
                                  "ПЕЧАТЬ РЕЗУЛЬТАТОВ",
                                  "ПЕРФОРИРОВАНИЕ",
                                  "I ПЕЧАТЬ ПРОГРАММЫ",
                                  "II ПЕЧАТЬ ПРОГРАММЫ",
                                  "МНОГОКРАТНАЯ ВЫДАЧА",
                                  "ОСТАНОВКА",
                                  "НЕИСПРАВНОСТЬ ПИТАНИЯ",
                                  "ОБРАЩЕНИЕ К НМЛ",
                                  "ОБРАЩЕНИЕ К НПЛ",
                                  "ПРОФ-КОНТРОЛЬ",
                                  "БЛОКИРОВКА СБРОСА РГ КОМАНД",
                                  "БЛОКИРОВКА ЗАПИСИ НМБ",
                                  "БЛОКИРОВКА ЗАПИСИ НМЛ",
                                  "БЛОКИРОВКА φ"};
    static const char *digits[] = {"0", "1", "2", "3", "4", "5", "6", "7"};
    if (id < SIGN_PLUS)
        return digits[id % 8];
    if (id < ADDRESS)
        return controls[id - SIGN_PLUS];
    if (id < BLOCK_PHI)
        return "ОСТАНОВКА ПО АДРЕСУ";
    if (id < TRANSFER)
        return right[id - BLOCK_PHI];
    if (id < INSPECT)
        return "ПЕРЕДАЧА УПРАВЛЕНИЯ";
    if (id < DIAL1)
        return "АДРЕС КОНТРОЛЬНОГО РЕГИСТРА";
    if (id < WATCH)
        return "КОНТРОЛЬ НАПРЯЖЕНИЙ";
    if (id < CONTROLS)
        return "";
    id -= CONTROLS;
    if (id < REG)
        return "СУММАТОР";
    if (id < CONTROL)
        return "РЕГИСТР АРИФМЕТИЧЕСКОГО УСТРОЙСТВА";
    if (id < OP)
        return "КОНТРОЛЬНЫЙ РЕГИСТР";
    if (id < PC)
        return "НОМЕР ОПЕРАЦИИ";
    if (id < COMMAND)
        return "СЧЕТЧИК КОМАНД";
    if (id < PHI)
        return "РЕГИСТР КОМАНД";
    return modes[id - PHI];
}
static void transliterate(const char *text, char *out)
{
    const BYTE *p = (const BYTE *)text;
    while (*p) {
        if (*p < 128)
            *out++ = *p++;
        else {
            unsigned c = ((*p & 31) << 6) | (p[1] & 63);
            const char *s = c >= 1040 && c < 1072 ? roman(c - 1040) : c == 966 ? "Phi" : "Omega";
            while (*s)
                *out++ = *s++;
            p += 2;
        }
    }
    *out = 0;
}
static void describe(int id, char *title, char *hint)
{
    char *cut;
    if (id < CONTROLS)
        control_hint(id, hint);
    else
        lamp_hint(id - CONTROLS, hint);
    strcpy(title, hint);
    cut = strstr(title, "  ");
    if (cut)
        *cut = 0;
    if (id < SIGN_PLUS)
        sprintf(title, "%s %02d   digit %d", id < 48 ? "Command" : "Number",
                id / 8 + 1 - (id >= 48 ? 6 : 0), id % 8);
    else if (id >= ADDRESS && id < BLOCK_PHI)
        sprintf(title, "Stop address bit %d", id - ADDRESS + 1);
    else if (id >= INSPECT && id < DIAL1)
        sprintf(title, "Drum address bit %d", id - INSPECT + 1);
    else if (id >= CONTROLS && id < CONTROLS + PHI) {
        int n = id - CONTROLS;
        int base = n < REG       ? SUM
                   : n < CONTROL ? REG
                   : n < OP      ? CONTROL
                   : n < PC      ? OP
                   : n < COMMAND ? PC
                                 : COMMAND;
        sprintf(title + strlen(title), " bit %02d", n - base + 1);
    }
}
const char *control_purpose(int id)
{
    if (id < SIGN_PLUS)
        return "Choose one octal digit per column. Transfer the bank with the lower side key.";
    if (id < POWER)
        return "The sign belongs to the number bank. The upper side keys release a bank. The lower "
               "keys transfer it.";
    if (id < DRUM_LOCK)
        return "Turn on mains, then heaters. Wait for bias before turning on the anode.";
    if (id == ERASE_LEFT || id == ERASE_RIGHT)
        return "Latch both erase controls to clear the drum. Press either again within one second "
               "to cancel.";
    if (id == INITIAL)
        return "Load the mounted punched tape. Use F5 to continue a program that stops after "
               "loading.";
    if (id == RESET)
        return "Abandon the current instruction or transfer and reset the processor.";
    if (id >= ADDRESS_ENABLE && id < BLOCK_PHI)
        return "Set the address bits and enable the address stop. Read the resulting octal address "
               "in the status bar.";
    if (id >= INSPECT && id < DIAL1)
        return "Select the drum address shown on the control register lamps.";
    if (id >= CONTROLS && id < CONTROLS + PHI)
        return "F6 stops for a stable reading. Right-click a lamp to copy the whole octal "
               "register.";
    if (id >= CONTROLS)
        return "This is an indicator. Hover on the console to read its current state.";
    if (id >= MAG_STOP && id <= TAPE_STOP)
        return "Open View > Tape drives to check media and write protection.";
    if (id >= PRINT_I && id <= PRINT_SUM)
        return "Ctrl+P opens the paper. Use Machine to select the printer format.";
    if (id >= DIAL1 && id <= DIAL2)
        return "Each click advances the voltage selector by one position.";
    return "Locate the control, then click it or press Space. The status bar explains any "
           "interlock.";
}
static void select_row(HWND w)
{
    HWND list = GetDlgItem(w, ITEMS);
    int index = SendMessage(list, LB_GETCURSEL, 0, 0);
    char body[640], hint[256], title[256], latin[160];
    selected = index < 0 ? -1 : (int)SendMessage(list, LB_GETITEMDATA, index, 0);
    if (selected < 0)
        strcpy(body, "No matches. Try an English name or Russian transliteration such as PUSK.");
    else if (selected < TOPICS)
        strcpy(body, topics[selected].body);
    else {
        int id = selected - TOPICS;
        describe(id, title, hint);
        transliterate(inscription(id), latin);
        sprintf(body, "%s\r\n%s\r\n\r\n%s", hint, latin, control_purpose(id));
    }
    SetDlgItemText(w, NOTES, body);
    EnableWindow(GetDlgItem(w, LOCATE), selected >= 0);
    InvalidateRect(GetDlgItem(w, DETAIL), NULL, TRUE);
}
/* The visible titles stay short. Include aliases in the search index only. */
static const char *aliases(int id)
{
    if (id == INITIAL)
        return "BOOT LOAD STARTUP PUNCH";
    if (id == RESET)
        return "RESTART CLEAR";
    if (id == STEP)
        return "NEXT INSTRUCTION F7";
    if (id == RUN)
        return "CONTINUE RESUME START";
    if (id == STOP_KEY)
        return "HALT PAUSE";
    if (id == PRINT_SUM)
        return "PRINT SUM ACCUMULATOR PAPER";
    if (id >= POWER && id < DRUM_LOCK)
        return "SUPPLY POWER";
    if (id < SIGN_PLUS)
        return "OCTAL KEYBOARD ENTRY";
    if (id >= INSPECT && id < DIAL1)
        return "MEMORY STORAGE";
    if (id >= CONTROLS && id < CONTROLS + REG)
        return "ACCUMULATOR SUM SUMMATOR";
    if (id >= CONTROLS + PC && id < CONTROLS + COMMAND)
        return "PC PROGRAM COUNTER SCHETCHIK SCHYOTCHIK";
    return "";
}
static int matches(const char *line, const char *query)
{
    char words[96], *word;
    strcpy(words, query);
    for (word = strtok(words, " \t"); word; word = strtok(NULL, " \t"))
        if (!strstr(line, word))
            return 0;
    return 1;
}
static void filter(HWND w, int initial)
{
    HWND list = GetDlgItem(w, ITEMS);
    char query[96], line[512], hint[256], title[256], latin[160];
    int i, match = 0;
    GetDlgItemText(w, FIND, query, sizeof query);
    CharUpper(query);
    SendMessage(list, WM_SETREDRAW, FALSE, 0);
    SendMessage(list, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < TOTAL; i++) {
        int row;
        if (i < TOPICS) {
            strcpy(title, topics[i].title);
            strcpy(line, title);
        } else {
            int id = i - TOPICS;
            describe(id, title, hint);
            transliterate(inscription(id), latin);
            sprintf(line, "%s %s %s", title, latin, aliases(id));
        }
        CharUpper(line);
        if (!matches(line, query))
            continue;
        row = SendMessage(list, LB_ADDSTRING, 0, (LPARAM)title);
        if (row >= 0) {
            SendMessage(list, LB_SETITEMDATA, row, i);
            if (i == initial)
                match = row;
        }
    }
    SendMessage(list, LB_SETCURSEL, match, 0);
    SendMessage(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, NULL, TRUE);
    sprintf(line, "%d matches", (int)SendMessage(list, LB_GETCOUNT, 0, 0));
    SetDlgItemText(w, COUNT_LABEL, line);
    select_row(w);
}
static int sample(void) { return selected < TOPICS ? topics[selected].sample : selected - TOPICS; }
static BOOL CALLBACK guide_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SendMessage(w, WM_SETICON, ICON_SMALL,
                    (LPARAM)LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(6)));
        SendMessage(GetDlgItem(w, FIND), EM_LIMITTEXT, 95, 0);
        SendMessage(GetDlgItem(w, ITEMS), LB_SETHORIZONTALEXTENT, 270, 0);
        filter(w, (int)lp);
        ShowWindow(w, SW_SHOW);
        UpdateWindow(w);
        return TRUE;
    case WM_DRAWITEM:
        if (wp == DETAIL) {
            DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)lp;
            FillRect(item->hDC, &item->rcItem, GetSysColorBrush(COLOR_WINDOW));
            if (selected >= 0)
                illustration(item->hDC, sample(), item->rcItem.right, item->rcItem.bottom,
                             &run.panel, inscription(sample()));
            return TRUE;
        }
        break;
    case WM_COMMAND:
        if (LOWORD(wp) == FIND && HIWORD(wp) == EN_CHANGE)
            filter(w, 0);
        if (LOWORD(wp) == ITEMS && HIWORD(wp) == LBN_SELCHANGE)
            select_row(w);
        if ((LOWORD(wp) == LOCATE || (LOWORD(wp) == ITEMS && HIWORD(wp) == LBN_DBLCLK)) &&
            selected >= 0)
            EndDialog(w, sample() + 1);
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)
            EndDialog(w, 0);
        return TRUE;
    }
    return FALSE;
}
int reference(HWND owner, int topic)
{
    return DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(50), owner, guide_proc,
                          topic < VIEW_COUNT ? topic : topic - VIEW_COUNT + TOPICS) -
           1;
}
