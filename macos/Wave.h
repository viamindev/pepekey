#import "../Motion.h"
#import "Pepe.h"
extern float speech_level(void);

@interface Wave:NSView {
 Motion motion;
 PepeMotion pose;
 double last;
 BOOL listening;
 CGContextRef bitmap;
}
@property(strong) NSTimer *tick;
@property BOOL pepe;
@end

@implementation Wave
-(void)dealloc {
 [_tick invalidate];
 if(bitmap)CGContextRelease(bitmap);
}
-(void)drawRect:(NSRect)dirty {
 if(self.pepe){
  drawPepe(NSGraphicsContext.currentContext.CGContext,self.bounds,pose,motion.reveal);
  return;
 }
 int scale=self.window.backingScaleFactor>=2?2:1;
 int w=RIBBON_POINT_WIDTH*scale,h=RIBBON_POINT_HEIGHT*scale;
 if(!bitmap||CGBitmapContextGetWidth(bitmap)!=(size_t)w){
  if(bitmap)CGContextRelease(bitmap);
  CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  bitmap=CGBitmapContextCreate(NULL,w,h,8,w*4,space,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
  CGColorSpaceRelease(space);
  if(!bitmap)return;
 }
 drawRibbon(CGBitmapContextGetData(bitmap),w,h,motion.phase,motion.level,motion.reveal);
 CGImageRef image=CGBitmapContextCreateImage(bitmap);
 CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
 CGContextSaveGState(ctx);
 CGContextSetBlendMode(ctx,kCGBlendModeCopy);
 CGContextDrawImage(ctx,self.bounds,image);
 CGContextRestoreGState(ctx);
 CGImageRelease(image);
}
-(void)hide {
 [_tick invalidate];_tick=nil;
 [self.window orderOut:nil];
}
-(void)advance {
 double now=NSProcessInfo.processInfo.systemUptime;
 double dt=now-last,level=listening?speech_level():0;
 double reveal=motion.reveal;
 PepeMotion previous=pose;
 advanceMotion(&motion,dt,level,listening);
 if(self.pepe)advancePepe(&pose,dt,level,motion.reduced);
 last=now;
 if(!listening&&motion.reveal<=0){[self hide];return;}
 // Keep sampling the meter, but skip identical frames between blinks.
 if(self.pepe && reveal==motion.reveal && previous.gaze==pose.gaze &&
    previous.beat==pose.beat && pepeBlink(previous.idle)==pepeBlink(pose.idle) &&
    pepeGlance(previous.idle)==pepeGlance(pose.idle))return;
 self.needsDisplay=YES;
}
-(void)start {
 [_tick invalidate];
 BOOL reduced=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
 if(!_tick||motion.reduced!=reduced)motion=newMotion(reduced);
 pose=(PepeMotion){0};
 listening=YES;
 last=NSProcessInfo.processInfo.systemUptime;
 self.needsDisplay=YES;
 __weak Wave *weakSelf=self;
 _tick=[NSTimer timerWithTimeInterval:reduced?0.1:1./30 repeats:YES block:^(NSTimer *t){
  [weakSelf advance];
 }];
 [NSRunLoop.mainRunLoop addTimer:_tick forMode:NSRunLoopCommonModes];
}
-(void)stop {
 listening=NO;
 if(motion.reduced||!motion.reveal)[self hide];
}
@end

@interface Listening:NSPanel
@end
@implementation Listening
-(BOOL)canBecomeKeyWindow{return NO;}
-(BOOL)canBecomeMainWindow{return NO;}
-(instancetype)init {
 NSRect bounds=NSMakeRect(0,0,RIBBON_POINT_WIDTH,RIBBON_POINT_HEIGHT);
 self=[super initWithContentRect:bounds styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 if(self){
  self.level=NSFloatingWindowLevel;self.ignoresMouseEvents=YES;self.hidesOnDeactivate=NO;
  self.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
  self.backgroundColor=NSColor.clearColor;self.opaque=NO;self.hasShadow=YES;
  self.contentView=[[Wave alloc]initWithFrame:bounds];
 }
 return self;
}
-(void)start {
 Wave *view=(Wave*)self.contentView;
 BOOL pepe=![NSUserDefaults.standardUserDefaults boolForKey:@"ribbonIndicator"];
 if(view.pepe!=pepe){
  [view hide];
  view.pepe=pepe;
  self.hasShadow=!pepe;
  [self setContentSize:pepe?NSMakeSize(116,84):NSMakeSize(RIBBON_POINT_WIDTH,RIBBON_POINT_HEIGHT)];
 }
 NSRect r=NSScreen.mainScreen.visibleFrame;
 [self setFrameOrigin:NSMakePoint(round(NSMidX(r)-NSWidth(self.frame)/2),NSMinY(r)+24)];
 [(Wave*)self.contentView start];[self orderFrontRegardless];
}
-(void)stop {[(Wave*)self.contentView stop];}
@end
