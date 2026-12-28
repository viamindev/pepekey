#pragma once
#include <gdiplus.h>

// GDI+ draws into the panel's premultiplied BGRA DIB. The shared artwork
// only nests saves for transforms and clipping inside a single shape.
typedef struct {
    GpGraphics *g;
    GpPath *path;
    GpPen *pen;
    GraphicsState saved[4];
    unsigned depth;
    double x,y;
} WinCanvas;
typedef WinCanvas *PepeCanvas;

static void pepeSave(PepeCanvas c) {
    GdipSaveGraphics(c->g,&c->saved[c->depth++]);
}
static void pepeRestore(PepeCanvas c) {
    GdipRestoreGraphics(c->g,c->saved[--c->depth]);
}
static void pepeTranslate(PepeCanvas c,double x,double y) {
    GdipTranslateWorldTransform(c->g,x,y,MatrixOrderPrepend);
}
static void pepeMove(PepeCanvas c,double x,double y) {
    GdipStartPathFigure(c->path);
    c->x=x; c->y=y;
}
static void pepeLine(PepeCanvas c,double x,double y) {
    GdipAddPathLine(c->path,c->x,c->y,x,y);
    c->x=x; c->y=y;
}
static void pepeCurve(PepeCanvas c,double a,double b,double d,double e,double x,double y) {
    GdipAddPathBezier(c->path,c->x,c->y,a,b,d,e,x,y);
    c->x=x; c->y=y;
}
static void pepeQuad(PepeCanvas c,double a,double b,double x,double y) {
    pepeCurve(c,(c->x+2*a)/3,(c->y+2*b)/3,(x+2*a)/3,(y+2*b)/3,x,y);
}
static void pepeClose(PepeCanvas c) {
    GdipClosePathFigure(c->path);
}
static void resetPath(PepeCanvas c) {
    // GDI+ restores Alternate fill on reset. Use nonzero winding on every shape.
    GdipResetPath(c->path);
    GdipSetPathFillMode(c->path,FillModeWinding);
}
static void pepeStroke(PepeCanvas c,double width,unsigned rgb) {
    GdipSetPenWidth(c->pen,width);
    GdipSetPenColor(c->pen,0xff000000|rgb);
    GdipDrawPath(c->g,c->pen,c->path);
    resetPath(c);
}
static void pepeFillPath(PepeCanvas c,unsigned rgb) {
    GpSolidFill *brush=NULL;
    if (GdipCreateSolidFill(0xff000000|rgb,&brush)==Ok) {
        GdipFillPath(c->g,(GpBrush*)brush,c->path);
        GdipDeleteBrush((GpBrush*)brush);
    }
}
static void pepeShade(PepeCanvas c,unsigned top,unsigned bottom,double width) {
    GpRectF box;
    GpLineGradient *brush=NULL;
    if (GdipGetPathWorldBounds(c->path,&box,NULL,NULL)==Ok &&
        GdipCreateLineBrushFromRect(&box,0xff000000|top,0xff000000|bottom,
                                    LinearGradientModeVertical,WrapModeTileFlipY,&brush)==Ok) {
        GdipFillPath(c->g,(GpBrush*)brush,c->path);
        GdipDeleteBrush((GpBrush*)brush);
    } else pepeFillPath(c,top);
    pepeInk(c,width);
}
static void pepeLid(PepeCanvas c,double x,double y) {
    pepeFillPath(c,0xfff6e8);
    pepeSave(c);
    GdipSetClipPath(c->g,c->path,CombineModeIntersect);
    GpSolidFill *brush=NULL;
    if (GdipCreateSolidFill(0xff050505,&brush)==Ok) {
        GdipFillEllipse(c->g,(GpBrush*)brush,x-49,y-45,98,90);
        GdipSetSolidFillColor(brush,0xfffff6e8);
        GdipFillEllipse(c->g,(GpBrush*)brush,x+1.5,y-5,25,16);
        GdipFillEllipse(c->g,(GpBrush*)brush,x-8,y-29,16,12);
        GdipDeleteBrush((GpBrush*)brush);
    }
    pepeRestore(c);
    pepeInk(c,10);
}
static void roundedKey(PepeCanvas c,double x,double y,double w,double h,double r) {
    double d=2*r;
    GdipAddPathArc(c->path,x+w-d,y,d,d,270,90);
    GdipAddPathArc(c->path,x+w-d,y+h-d,d,d,0,90);
    GdipAddPathArc(c->path,x,y+h-d,d,d,90,90);
    GdipAddPathArc(c->path,x,y,d,d,180,90);
    pepeClose(c);
}
static void pepeKey(PepeCanvas c,int w,int h,double skew,unsigned edge,unsigned cap) {
    GpMatrix *matrix=NULL;
    if (GdipCreateMatrix2(1,0,skew,1,0,0,&matrix)==Ok) {
        GdipMultiplyWorldTransform(c->g,matrix,MatrixOrderPrepend);
        GdipDeleteMatrix(matrix);
    }
    roundedKey(c,0,0,w,h,10);
    pepeFillPath(c,edge);
    resetPath(c);
    roundedKey(c,4,3,w-8,h*.56-3,8);
    pepeFillPath(c,cap);
    resetPath(c);
    roundedKey(c,0,0,w,h,10);
    pepeInk(c,8.5);
}
