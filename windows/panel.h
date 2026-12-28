// One persistent DIB per recording, no activation or hit-testing.
#include "../Motion.h"
static struct {
    HWND window;
    HDC dc;
    HBITMAP image;
    HGDIOBJ original;
    uint32_t *pixels;
    Motion motion;
    ULONGLONG last;
    POINT origin;
    SIZE size;
} panel;

static void hidePanel(void) {
    if (!panel.window)
        return;
    KillTimer(panel.window, 1);
    ShowWindow(panel.window, SW_HIDE);
    if (panel.original)
        SelectObject(panel.dc, panel.original);
    if (panel.image)
        DeleteObject(panel.image);
    if (panel.dc)
        DeleteDC(panel.dc);
    DestroyWindow(panel.window);
    memset(&panel, 0, sizeof panel);
}

static void frame(BOOL listening) {
    ULONGLONG now = GetTickCount64();
    Motion *m = &panel.motion;
    advanceMotion(m, (now - panel.last) / 1000., listening ? speech_level() : 0, listening);
    panel.last = now;
    if (!listening && !m->reveal) {
        hidePanel();
        return;
    }
    drawRibbon(panel.pixels, panel.size.cx, panel.size.cy, m->phase, m->level, m->reveal);
    POINT zero = {0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(panel.window, NULL, &panel.origin, &panel.size, panel.dc, &zero, 0, &blend,
                        ULW_ALPHA);
}

static void showPanel(HWND foreground) {
    hidePanel();
    MONITORINFO info = {.cbSize = sizeof info};
    GetMonitorInfoW(MonitorFromWindow(foreground, MONITOR_DEFAULTTOPRIMARY), &info);
    UINT dpi = GetDpiForWindow(foreground);
    if (!dpi)
        dpi = 96;
    int w = MulDiv(RIBBON_POINT_WIDTH, dpi, 96), h = MulDiv(RIBBON_POINT_HEIGHT, dpi, 96);
    panel.origin =
        (POINT){(info.rcWork.left + info.rcWork.right - w) / 2, info.rcWork.bottom - h - MulDiv(24, dpi, 96)};
    panel.size = (SIZE){w, h};
    panel.window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
                                       WS_EX_TOPMOST,
                                   L"VoxKeyRibbon", L"", WS_POPUP, panel.origin.x, panel.origin.y, w, h, NULL,
                                   NULL, GetModuleHandleW(NULL), NULL);
    if (!panel.window)
        return;
    BITMAPINFO b = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                  .biWidth = w,
                                  .biHeight = -h,
                                  .biPlanes = 1,
                                  .biBitCount = 32}};
    panel.dc = CreateCompatibleDC(NULL);
    panel.image = CreateDIBSection(panel.dc, &b, DIB_RGB_COLORS, (void **)&panel.pixels, NULL, 0);
    if (!panel.dc || !panel.image) {
        hidePanel();
        return;
    }
    panel.original = SelectObject(panel.dc, panel.image);
    BOOL animate = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    panel.motion = newMotion(!animate);
    panel.last = GetTickCount64();
    SetTimer(panel.window, 1, animate ? 33 : 100, NULL);
    ShowWindow(panel.window, SW_SHOWNOACTIVATE);
}
