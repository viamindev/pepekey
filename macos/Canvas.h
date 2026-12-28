#pragma once
#include <CoreGraphics/CoreGraphics.h>
typedef CGContextRef PepeCanvas;
#define pepeMove CGContextMoveToPoint
#define pepeLine CGContextAddLineToPoint
#define pepeCurve CGContextAddCurveToPoint
#define pepeQuad CGContextAddQuadCurveToPoint
#define pepeClose CGContextClosePath
#define pepeSave CGContextSaveGState
#define pepeRestore CGContextRestoreGState
#define pepeTranslate CGContextTranslateCTM

static void pepeFill(CGContextRef c,unsigned rgb){
 CGContextSetRGBFillColor(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,1);
}

static void pepeStroke(CGContextRef c,double width,unsigned rgb){
 CGContextSetRGBStrokeColor(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,1);
 CGContextSetLineWidth(c,width);
 CGContextStrokePath(c);
}

// Paint a gradient inside the current outline, retaining it for the ink stroke.
static void pepeShade(CGContextRef c,unsigned top,unsigned bottom,double width){
 CGPathRef path=CGContextCopyPath(c);
 CGRect box=CGPathGetPathBoundingBox(path);
 CGFloat colors[]={(top>>16)/255.,((top>>8)&255)/255.,(top&255)/255.,1,
                   (bottom>>16)/255.,((bottom>>8)&255)/255.,(bottom&255)/255.,1};
 CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
 CGGradientRef gradient=CGGradientCreateWithColorComponents(space,colors,NULL,2);
 CGContextSaveGState(c);
 CGContextClip(c);
 CGContextDrawLinearGradient(c,gradient,box.origin,CGPointMake(box.origin.x,CGRectGetMaxY(box)),0);
 CGContextRestoreGState(c);
 CGGradientRelease(gradient);
 CGColorSpaceRelease(space);
 if(width){CGContextAddPath(c,path);pepeInk(c,width);}
 CGPathRelease(path);
}

static void pepeOval(CGContextRef c,double x,double y,double rx,double ry,unsigned rgb){
 pepeFill(c,rgb);
 CGContextFillEllipseInRect(c,CGRectMake(x-rx,y-ry,2*rx,2*ry));
}

static void pepeLid(CGContextRef c,double x,double y){
 CGPathRef lid=CGContextCopyPath(c);
 CGContextSaveGState(c);
 CGContextClip(c);
 pepeFill(c,0xfff6e8);
 CGContextFillRect(c,CGPathGetBoundingBox(lid));
 pepeOval(c,x,y,49,45,0x050505);
 pepeOval(c,x+14,y+3,12.5,8,0xfff6e8);
 pepeOval(c,x,y-23,8,6,0xfff6e8);
 CGContextRestoreGState(c);
 CGContextAddPath(c,lid);
 pepeInk(c,10);
 CGPathRelease(lid);
}

static void pepeKey(CGContextRef c,int w,int h,double skew,unsigned edge,unsigned cap){
  CGContextConcatCTM(c,CGAffineTransformMake(1,0,skew,1,0,0));
  CGPathRef base=CGPathCreateWithRoundedRect(CGRectMake(0,0,w,h),10,10,NULL);
  CGPathRef top=CGPathCreateWithRoundedRect(CGRectMake(4,3,w-8,h*.56-3),8,8,NULL);
  pepeFill(c,edge);CGContextAddPath(c,base);CGContextFillPath(c);
  pepeFill(c,cap);CGContextAddPath(c,top);CGContextFillPath(c);
  CGContextAddPath(c,base);pepeInk(c,8.5);
  CGPathRelease(base);CGPathRelease(top);
}
