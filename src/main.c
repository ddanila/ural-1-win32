#include "console.h"
#include <string.h>
enum { FIT = 101, ACTUAL, LARGER, SMALLER, DEMO, ABOUT, EXIT_APP };
static ConsoleState state;
static int demo, zoom, page[2], offset[2], extent[2], dirty = 1;
static HDC cache;
static HBITMAP image, original;
static void preview(HWND window, int enabled)
{
    int i;
    demo = enabled;
    memset(&state, 0, sizeof state);
    state.hour = 1;
    state.minute = 48;
    state.second = 56;
    if (demo) {
        for (i = 0; i < COMMAND + 18; i++)
            state.lamp[i] = (i * 37 % 23) < 7;
        state.lamp[OMEGA] = state.lamp[MODES + 2] = state.lamp[MODES + 7] = 1;
        for (i = 0; i < 18; i++)
            state.key[8 * i + (i * 3 % 8)] = 1;
        state.key[POWER] = state.key[POWER + 2] = state.key[POWER + 4] = 1;
        state.key[STOP_KEY] = state.key[TRANSFER + 4] = state.key[INSPECT + 6] = 1;
        state.key[ADDRESS_ENABLE] = state.key[ADDRESS + 3] = state.key[PRINT_I] = 1;
        state.volts = 220;
        state.selector[0] = 4;
        state.selector[1] = 7;
    }
    CheckMenuItem(GetMenu(window), DEMO, MF_BYCOMMAND | (demo ? MF_CHECKED : MF_UNCHECKED));
    dirty = 1;
    InvalidateRect(window, NULL, FALSE);
}
static void release(void)
{
    if (cache) {
        SelectObject(cache, original);
        DeleteObject(image);
        DeleteDC(cache);
        cache = NULL;
    }
}
static void layout(HWND w)
{
    RECT r;
    int i;
    static int busy;
    if (busy || IsIconic(w))
        return;
    busy = 1;
    ShowScrollBar(w, SB_BOTH, zoom != 0);
    GetClientRect(w, &r);
    if (r.right != page[0] || r.bottom != page[1])
        release();
    page[0] = r.right;
    page[1] = r.bottom;
    extent[0] =
        zoom ? WIDTH * zoom / 100 : max(1, min(r.right - 12, (r.bottom - 12) * WIDTH / HEIGHT));
    extent[1] = (extent[0] * HEIGHT + WIDTH / 2) / WIDTH;
    for (i = 0; i < 2; i++) {
        SCROLLINFO info;
        offset[i] = max(0, min(offset[i], extent[i] - page[i]));
        if (!zoom)
            continue;
        info.cbSize = sizeof info;
        info.fMask = SIF_PAGE | SIF_RANGE | SIF_POS | SIF_DISABLENOSCROLL;
        info.nMin = 0;
        info.nMax = extent[i] - 1;
        info.nPage = page[i];
        info.nPos = offset[i];
        SetScrollInfo(w, i ? SB_VERT : SB_HORZ, &info, TRUE);
    }
    busy = 0;
    dirty = 1;
    InvalidateRect(w, NULL, FALSE);
}
static void scroll(HWND w, int axis, int code, int thumb)
{
    int pos = offset[axis];
    switch (code) {
    case SB_LINEUP:
        pos -= 32;
        break;
    case SB_LINEDOWN:
        pos += 32;
        break;
    case SB_PAGEUP:
        pos -= page[axis];
        break;
    case SB_PAGEDOWN:
        pos += page[axis];
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        pos = thumb;
        break;
    case SB_TOP:
        pos = 0;
        break;
    case SB_BOTTOM:
        pos = extent[axis];
        break;
    default:
        return;
    }
    offset[axis] = max(0, min(pos, extent[axis] - page[axis]));
    SetScrollPos(w, axis ? SB_VERT : SB_HORZ, offset[axis], TRUE);
    dirty = 1;
    InvalidateRect(w, NULL, FALSE);
}
static void paint(HWND w)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    if (!cache && r.right > 0 && r.bottom > 0 && r.right <= 4096 && r.bottom <= 4096) {
        cache = CreateCompatibleDC(dc);
        if (cache) {
            image = CreateCompatibleBitmap(dc, r.right, r.bottom);
            if (image)
                original = SelectObject(cache, image);
            else {
                DeleteDC(cache);
                cache = NULL;
            }
        }
        dirty = 1;
    }
    if (dirty || !cache) {
        HDC target = cache ? cache : dc;
        int x = max(0, (r.right - extent[0]) / 2) - offset[0];
        int y = max(0, (r.bottom - extent[1]) / 2) - offset[1];
        FillRect(target, &r, GetSysColorBrush(COLOR_APPWORKSPACE));
        draw_console(target, extent[0], x, y, &state);
        dirty = 0;
    }
    if (cache)
        BitBlt(dc, 0, 0, r.right, r.bottom, cache, 0, 0, SRCCOPY);
    EndPaint(w, &ps);
}
static LRESULT CALLBACK window_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    int size;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(w);
        return 0;
    case WM_SIZE:
        layout(w);
        return 0;
    case WM_SYSCOLORCHANGE:
    case WM_DISPLAYCHANGE:
        release();
        layout(w);
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL:
        scroll(w, msg == WM_VSCROLL, LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
            scroll(w, wp == VK_UP || wp == VK_DOWN,
                   wp == VK_LEFT || wp == VK_UP ? SB_LINEUP : SB_LINEDOWN, 0);
            return 0;
        case VK_ADD:
        case VK_OEM_PLUS:
            wp = LARGER;
            break;
        case VK_SUBTRACT:
        case VK_OEM_MINUS:
            wp = SMALLER;
            break;
        case '0':
            wp = FIT;
            break;
        case '1':
            wp = ACTUAL;
            break;
        case 'D':
            wp = DEMO;
            break;
        default:
            return DefWindowProc(w, msg, wp, lp);
        }
    /* Fall through to the corresponding menu command. */
    case WM_COMMAND:
        size = extent[0] * 100 / WIDTH;
        switch (LOWORD(wp)) {
        case FIT:
            zoom = 0;
            break;
        case ACTUAL:
            zoom = 100;
            break;
        case LARGER:
            zoom = min(400, max(25, (size / 25 + 1) * 25));
            break;
        case SMALLER:
            zoom = max(25, (size - 1) / 25 * 25);
            break;
        case DEMO:
            preview(w, !demo);
            return 0;
        case ABOUT:
            MessageBoxA(
                w,
                "Ural-1  /  Console preview\n\nSmolnikov, 1961  -  Figures II.7 and II.8\nDanila's "
                "Archive of Computing\n\nStatic drawing. D toggles the lamp demonstration.",
                "About Ural-1", MB_OK | MB_ICONINFORMATION);
            return 0;
        case EXIT_APP:
            DestroyWindow(w);
            return 0;
        default:
            return 0;
        }
        layout(w);
        return 0;
    case WM_DESTROY:
        release();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    HMENU menu = CreateMenu(), file = CreatePopupMenu(), view = CreatePopupMenu(),
          help = CreatePopupMenu();
    (void)previous;
    memset(&wc, 0, sizeof wc);
    wc.hInstance = instance;
    wc.lpfnWndProc = window_proc;
    wc.lpszClassName = "UralDesk";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(1));
    if (!RegisterClass(&wc))
        return 1;
    AppendMenu(file, MF_STRING, EXIT_APP, "E&xit");
    AppendMenu(view, MF_STRING, FIT, "&Fit window\t0");
    AppendMenu(view, MF_STRING, ACTUAL, "&Actual size\t1");
    AppendMenu(view, MF_STRING, LARGER, "Zoom &in\t+");
    AppendMenu(view, MF_STRING, SMALLER, "Zoom &out\t-");
    AppendMenu(view, MF_SEPARATOR, 0, NULL);
    AppendMenu(view, MF_STRING, DEMO, "&Demonstration\tD");
    AppendMenu(help, MF_STRING, ABOUT, "&About Ural-1...");
    AppendMenu(menu, MF_POPUP, (UINT)file, "&File");
    AppendMenu(menu, MF_POPUP, (UINT)view, "&View");
    AppendMenu(menu, MF_POPUP, (UINT)help, "&Help");
    w = CreateWindow(wc.lpszClassName, "Ural-1", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                     1024, 724, NULL, menu, instance, NULL);
    if (!w)
        return 1;
    preview(w, strstr(args, "/demo") != NULL);
    ShowWindow(w, show == SW_SHOWMINIMIZED ? show : SW_SHOWMAXIMIZED);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
