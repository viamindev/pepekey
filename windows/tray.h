#pragma once
#include "../TrayIcon.h"

// Shell_NotifyIcon requires an HICON. Rasterize the paths once per state
// change at the taskbar's pixel size, with a premultiplied transparent edge.
static HICON frogIcon(TrayPose pose, int size) {
    GdiplusStartupInput input = {.GdiplusVersion = 1};
    ULONG_PTR token;
    if (GdiplusStartup(&token, &input, NULL) != Ok)
        return NULL;
    GpBitmap *bitmap = NULL;
    WinCanvas canvas = {0};
    HICON icon = NULL;
    if (GdipCreateBitmapFromScan0(size, size, 0, PixelFormat32bppPARGB, NULL, &bitmap) == Ok &&
        GdipGetImageGraphicsContext((GpImage *)bitmap, &canvas.g) == Ok &&
        GdipCreatePath(FillModeWinding, &canvas.path) == Ok &&
        GdipCreatePen1(0xff000000, 1, UnitWorld, &canvas.pen) == Ok) {
        GdipGraphicsClear(canvas.g, 0);
        GdipSetSmoothingMode(canvas.g, SmoothingModeAntiAlias);
        GdipSetPixelOffsetMode(canvas.g, PixelOffsetModeHalf);
        GdipSetPenLineJoin(canvas.pen, LineJoinRound);
        GdipSetPenLineCap197819(canvas.pen, LineCapRound, LineCapRound, DashCapRound);
        GdipScaleWorldTransform(canvas.g, size / 24.f, size / 24.f, MatrixOrderPrepend);
        trayFace(&canvas, pose);
        GdipDeleteGraphics(canvas.g);
        canvas.g = NULL;
        GdipCreateHICONFromBitmap(bitmap, &icon);
    }
    if (canvas.pen)
        GdipDeletePen(canvas.pen);
    if (canvas.path)
        GdipDeletePath(canvas.path);
    if (canvas.g)
        GdipDeleteGraphics(canvas.g);
    if (bitmap)
        GdipDisposeImage((GpImage *)bitmap);
    GdiplusShutdown(token);
    return icon;
}

static HICON ownedIcon;
static TrayPose currentPose;
static int currentSize;
static void refreshIcon(TrayPose pose) {
    HWND bar = FindWindowW(L"Shell_TrayWnd", NULL);
    UINT dpi = bar ? GetDpiForWindow(bar) : GetDpiForSystem();
    int size = GetSystemMetricsForDpi(SM_CXSMICON, dpi ? dpi : 96);
    if (ownedIcon && currentPose == pose && currentSize == size)
        return;
    HICON icon = frogIcon(pose, size);
    if (!icon)
        return;
    if (ownedIcon)
        DestroyIcon(ownedIcon);
    ownedIcon = tray.hIcon = icon;
    currentPose = pose;
    currentSize = size;
    tray.uFlags |= NIF_ICON;
}
