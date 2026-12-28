#import "../Pepe.h"
extern float speech_level(void);

static void drawPepe(CGContextRef c,CGRect box,PepeMotion p,double reveal){
 CGContextClearRect(c,box);
 if(reveal<=0)return;
 CGContextSaveGState(c);
 CGContextSetAlpha(c,reveal);
 CGContextBeginTransparencyLayer(c,NULL);
 CGContextTranslateCTM(c,CGRectGetMinX(box),CGRectGetMaxY(box)-5*(1-reveal));
 CGContextScaleCTM(c,box.size.width/842,-box.size.height/610);
 CGContextTranslateCTM(c,0,-170);
 CGContextSetLineCap(c,kCGLineCapRound);
 CGContextSetLineJoin(c,kCGLineJoinRound);
 paintPepe(c,p);
 CGContextEndTransparencyLayer(c);
 CGContextRestoreGState(c);
}

@interface IndicatorView:NSView {
 Motion motion;
 double last;
 BOOL listening;
}
@property(strong) NSTimer *tick;
@end

@implementation IndicatorView
-(void)dealloc { [_tick invalidate]; }
-(void)drawRect:(NSRect)dirty {
 drawPepe(NSGraphicsContext.currentContext.CGContext,self.bounds,motion.pose,motion.reveal);
}
-(void)hide {
 [_tick invalidate];_tick=nil;
 [self.window orderOut:nil];
}
-(void)advance {
 double now=NSProcessInfo.processInfo.systemUptime;
 double dt=now-last,level=listening?speech_level():0;
 double reveal=motion.reveal;
 PepeMotion previous=motion.pose;
 advanceMotion(&motion,dt,level,listening);
 PepeMotion pose=motion.pose;
 last=now;
 if(!listening&&motion.reveal<=0){[self hide];return;}
 // Keep sampling the meter, but skip identical frames between blinks.
 if(reveal==motion.reveal && previous.gaze==pose.gaze &&
    previous.beat==pose.beat && pepeBlink(previous.idle)==pepeBlink(pose.idle) &&
    pepeGlance(previous.idle)==pepeGlance(pose.idle))return;
 self.needsDisplay=YES;
}
-(void)start {
 [_tick invalidate];
 BOOL reduced=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
 if(!_tick||motion.reduced!=reduced)motion=newMotion(reduced);
 motion.pose=(PepeMotion){0};
 listening=YES;
 last=NSProcessInfo.processInfo.systemUptime;
 self.needsDisplay=YES;
 __weak IndicatorView *weakSelf=self;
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
 NSRect bounds=NSMakeRect(0,0,PEPE_WIDTH,PEPE_HEIGHT);
 self=[super initWithContentRect:bounds styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 if(self){
  self.level=NSFloatingWindowLevel;self.ignoresMouseEvents=YES;self.hidesOnDeactivate=NO;
  self.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
  self.backgroundColor=NSColor.clearColor;self.opaque=NO;self.hasShadow=NO;
  self.contentView=[[IndicatorView alloc]initWithFrame:bounds];
 }
 return self;
}
-(void)start {
 NSRect r=NSScreen.mainScreen.visibleFrame;
 [self setFrameOrigin:NSMakePoint(round(NSMidX(r)-NSWidth(self.frame)/2),NSMinY(r)+24)];
 [(IndicatorView*)self.contentView start];[self orderFrontRegardless];
}
-(void)stop {[(IndicatorView*)self.contentView stop];}
@end
