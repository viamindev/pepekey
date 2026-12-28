// Render each icon at its target resolution from the indicator artwork.
#import <Cocoa/Cocoa.h>
#import "../Pepe.h"

static NSData *png(int n){
 NSBitmapImageRep *image=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
   pixelsWide:n pixelsHigh:n bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
   isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
 NSGraphicsContext *gc=[NSGraphicsContext graphicsContextWithBitmapImageRep:image];
 [NSGraphicsContext saveGraphicsState];
 NSGraphicsContext.currentContext=gc;
 CGContextRef c=gc.CGContext;
 CGContextClearRect(c,CGRectMake(0,0,n,n));
 CGContextScaleCTM(c,n/1024.,n/1024.);
 NSBezierPath *base=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(92,92,840,840) xRadius:190 yRadius:190];
 NSColor *a=[NSColor colorWithSRGBRed:.075 green:.105 blue:.145 alpha:1];
 NSColor *b=[NSColor colorWithSRGBRed:.14 green:.245 blue:.27 alpha:1];
 [[[NSGradient alloc] initWithStartingColor:a endingColor:b] drawInBezierPath:base angle:90];
 CGContextTranslateCTM(c,124,798);
 CGContextScaleCTM(c,776./842,-776./842);
 CGContextTranslateCTM(c,0,-170);
 CGContextSetLineCap(c,kCGLineCapRound);
 CGContextSetLineJoin(c,kCGLineJoinRound);
 paintPepe(c,(PepeMotion){0});
 [NSGraphicsContext restoreGraphicsState];
 return [image representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}
int main(int argc,char **argv){@autoreleasepool{
 if(argc!=2)return 1;
 NSString *dir=[NSString stringWithUTF8String:argv[1]];
 int sizes[]={16,32,128,256,512};
 for(unsigned i=0;i<5;i++)for(int scale=1;scale<=2;scale++){
  int n=sizes[i];
  NSString *file=[NSString stringWithFormat:@"icon_%dx%d%@.png",n,n,scale==2?@"@2x":@""];
  if(![png(n*scale) writeToFile:[dir stringByAppendingPathComponent:file] atomically:YES])return 2;
 }
 return 0;
}}
