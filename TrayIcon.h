#pragma once
#include "Pepe.h"

// A 24-unit silhouette shared by Core Graphics and GDI+. Cut the features
// out of the macOS template so the system can tint it on any menu bar.
typedef enum { TrayRest, TrayListen, TrayThink, TrayAlert } TrayPose;

static void trayPaint(PepeCanvas c, unsigned color, double width, bool cut) {
#ifdef __APPLE__
    CGContextSetBlendMode(c, cut ? kCGBlendModeClear : kCGBlendModeNormal);
    if (width) pepeStroke(c, width, 0);
    else { pepeFill(c, 0); CGContextFillPath(c); }
#else
    (void)cut;
    if (width) pepeStroke(c, width, color);
    else { pepeFillPath(c, color); resetPath(c); }
#endif
}

static void trayDisc(PepeCanvas c, double x, double y, double r, unsigned color, bool cut) {
    double k = .552285 * r;
    pepeMove(c,x+r,y);
    pepeCurve(c,x+r,y+k,x+k,y+r,x,y+r);
    pepeCurve(c,x-k,y+r,x-r,y+k,x-r,y);
    pepeCurve(c,x-r,y-k,x-k,y-r,x,y-r);
    pepeCurve(c,x+k,y-r,x+r,y-k,x+r,y);
    pepeClose(c);
    trayPaint(c,color,0,cut);
}

static void trayFace(PepeCanvas c, TrayPose pose) {
    const unsigned ink = 0x10251f;
    const unsigned skin = pose == TrayListen ? 0xff7566 : pose == TrayThink ? 0x90dafa :
                          pose == TrayAlert ? 0xffc457 : 0x99e573;
    // Twin raised brows and one continuous cheek contour.
    pepeMove(c,2,12);
    pepeCurve(c,1,5,7,1,12,5.6);
    pepeCurve(c,17,1,23,5,22,12);
    pepeCurve(c,25,17,20,21,12,21);
    pepeCurve(c,4,21,-1,17,2,12);
    pepeClose(c);
#ifdef __APPLE__
    trayPaint(c,skin,0,false);
#else
    pepeFillPath(c,skin);
    pepeStroke(c,1.55,ink);
#endif
    for (int i=0;i<2;i++) {
        double x = i ? 16.4 : 7.6;
        trayDisc(c,x,9,3.55,0xffffff,true);
        trayDisc(c,x+.65,9.45,1.85,ink,false);
    }
    if (pose == TrayRest) {
        pepeMove(c,5.7,15);
        pepeCurve(c,8.4,17.7,15.6,17.7,18.3,15);
        trayPaint(c,ink,2.1,true);
    } else if (pose == TrayThink) {
        for (int i=0;i<3;i++) trayDisc(c,7+5*i,16.3,1.45,ink,true);
    } else if (pose == TrayListen) {
        for (int i=-1;i<=1;i++) {
            double length = i ? .8 : 2.25;
            pepeMove(c,12+4*i,16.25-length);
            pepeLine(c,12+4*i,16.25+length);
        }
        trayPaint(c,ink,2.4,true);
    } else {
        pepeMove(c,7,17.3);
        pepeCurve(c,9.5,14,14.5,14,17,17.3);
        trayPaint(c,ink,2.3,true);
    }
}

#ifdef __APPLE__
static NSImage *menuFrog(TrayPose pose, NSString *label) {
    NSImage *image = [NSImage imageWithSize:NSMakeSize(20,20) flipped:YES
                             drawingHandler:^BOOL(NSRect rect) {
        CGContextRef c = NSGraphicsContext.currentContext.CGContext;
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,rect.origin.x,rect.origin.y);
        CGContextScaleCTM(c,rect.size.width/24,rect.size.height/24);
        CGContextSetLineCap(c,kCGLineCapRound);
        trayFace(c,pose);
        CGContextRestoreGState(c);
        return YES;
    }];
    image.template = YES;
    image.accessibilityDescription = label;
    return image;
}
#endif
