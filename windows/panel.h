// One persistent DIB per recording, no activation or hit-testing.
#include "../Pepe.h"
static struct {
    HWND window;
    HDC dc;
    HBITMAP image;
    HGDIOBJ original;
    uint32_t *pixels;
    Motion motion;
    ULONG_PTR token;
    GpBitmap *bitmap;
    WinCanvas canvas;
    ULONGLONG last;
    POINT origin;
    SIZE size;
} panel;

static void hidePanel(void) {
    if (!panel.window)
        return;
    KillTimer(panel.window, 1);
    ShowWindow(panel.window, SW_HIDE);
    if (panel.canvas.pen) GdipDeletePen(panel.canvas.pen);
    if (panel.canvas.path) GdipDeletePath(panel.canvas.path);
    if (panel.canvas.g) GdipDeleteGraphics(panel.canvas.g);
    if (panel.bitmap) GdipDisposeImage((GpImage*)panel.bitmap);
    if (panel.token) GdiplusShutdown(panel.token);
    if (panel.original)
        SelectObject(panel.dc, panel.original);
    if (panel.image)
        DeleteObject(panel.image);
    if (panel.dc)
        DeleteDC(panel.dc);
    DestroyWindow(panel.window);
    memset(&panel, 0, sizeof panel);
}

static void frame(BOOL listening,double level) {
    ULONGLONG now = GetTickCount64();
    Motion *m = &panel.motion;
    advanceMotion(m, (now - panel.last) / 1000., listening ? level : 0, listening);
    panel.last = now;
    if (!listening && !m->reveal) {
        hidePanel();
        return;
    }
    PepeCanvas c=&panel.canvas;
    GdipGraphicsClear(c->g,0);
    pepeSave(c);
    pepeTranslate(c,0,5*(1-m->reveal));
    GdipScaleWorldTransform(c->g,panel.size.cx/842.f,panel.size.cy/610.f,MatrixOrderPrepend);
    pepeTranslate(c,0,-170);
    paintPepe(c,m->pose);
    pepeRestore(c);
    GdipFlush(c->g,FlushIntentionSync);
    POINT zero = {0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, (BYTE)(255*m->reveal), AC_SRC_ALPHA};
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
    int w = MulDiv(PEPE_WIDTH, dpi, 96), h = MulDiv(PEPE_HEIGHT, dpi, 96);
    panel.origin =
        (POINT){(info.rcWork.left + info.rcWork.right - w) / 2, info.rcWork.bottom - h - MulDiv(24, dpi, 96)};
    panel.size = (SIZE){w, h};
    panel.window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
                                       WS_EX_TOPMOST,
                                   L"PepeKeyIndicator", L"", WS_POPUP, panel.origin.x, panel.origin.y, w, h, NULL,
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
    GdiplusStartupInput input={.GdiplusVersion=1};
    PepeCanvas c=&panel.canvas;
    if (GdiplusStartup(&panel.token,&input,NULL)!=Ok ||
        GdipCreateBitmapFromScan0(w,h,w*4,PixelFormat32bppPARGB,(BYTE*)panel.pixels,&panel.bitmap)!=Ok ||
        GdipGetImageGraphicsContext((GpImage*)panel.bitmap,&c->g)!=Ok ||
        GdipCreatePath(FillModeWinding,&c->path)!=Ok ||
        GdipCreatePen1(0xff000000,1,UnitWorld,&c->pen)!=Ok) {
        hidePanel();
        return;
    }
    GdipSetSmoothingMode(c->g,SmoothingModeAntiAlias);
    GdipSetPenLineJoin(c->pen,LineJoinRound);
    GdipSetPenLineCap197819(c->pen,LineCapRound,LineCapRound,DashCapRound);
    BOOL animate = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    panel.motion = newMotion(!animate);
    panel.last = GetTickCount64();
    if (!SetTimer(panel.window, 1, animate ? 33 : 100, NULL)) {hidePanel();return;}
    ShowWindow(panel.window, SW_SHOWNOACTIVATE);
}
