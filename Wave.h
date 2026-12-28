extern float speech_level(void);
@interface Wave:NSView
@property double level,phase;
@property BOOL reduced;
@property(strong) NSTimer *tick;
@end
@implementation Wave
-(void)drawRect:(NSRect)dirty{
 [NSGraphicsContext saveGraphicsState];
 [[NSColor colorWithSRGBRed:0.045 green:0.055 blue:0.105 alpha:0.92] setFill];
 NSBezierPath *pill=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,1,1) xRadius:19 yRadius:19];
 [pill fill];[[NSColor colorWithWhite:1 alpha:0.21] setStroke];pill.lineWidth=0.8;[pill stroke];
 NSColor *colors[]={
 [NSColor colorWithSRGBRed:0.12 green:0.93 blue:1 alpha:0.95],
 [NSColor colorWithSRGBRed:0.52 green:0.39 blue:1 alpha:0.94],
 [NSColor colorWithSRGBRed:1 green:0.27 blue:0.63 alpha:0.89]};
 CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
 CGContextSetBlendMode(ctx,kCGBlendModePlusLighter);
 for(int j=0;j<3;j++){
 NSBezierPath *path=[NSBezierPath bezierPath];
 for(int i=0;i<=104;i++){
 double x=i/104.,env=sin(M_PI*x);
 double y=21+env*(2.5+12*_level)*sin(10*x+_phase*(j==1?-1:1)+j*2.1)*(0.65+0.35*cos(5*x-j*1.6));
 NSPoint p=NSMakePoint(16+i,y);
 if(i)[path lineToPoint:p];else [path moveToPoint:p];
 }
 path.lineCapStyle=NSLineCapStyleRound;
 [[colors[j] colorWithAlphaComponent:0.10] setStroke];path.lineWidth=7;[path stroke];
 [colors[j] setStroke];path.lineWidth=1.85;[path stroke];
 }
 [NSGraphicsContext restoreGraphicsState];
}
-(void)start{
 _level=0;_phase=0;_reduced=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
 __weak Wave *weakSelf=self;
 _tick=[NSTimer timerWithTimeInterval:_reduced?0.12:1./24 repeats:YES block:^(NSTimer *t){
 Wave *v=weakSelf;
 double target=speech_level();
 v.level+=(target-v.level)*(target>v.level?0.68:0.23);
 if(!v.reduced)v.phase+=0.18+v.level*0.16;
 v.needsDisplay=YES;
 }];
 [NSRunLoop.mainRunLoop addTimer:_tick forMode:NSRunLoopCommonModes];
}
-(void)stop{[_tick invalidate];_tick=nil;}
@end
@interface Listening:NSPanel
@end
@implementation Listening
-(BOOL)canBecomeKeyWindow{return NO;}
-(BOOL)canBecomeMainWindow{return NO;}
-(instancetype)init{
 self=[super initWithContentRect:NSMakeRect(0,0,136,42) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
 if(self){
 self.level=NSFloatingWindowLevel;self.ignoresMouseEvents=YES;self.hidesOnDeactivate=NO;
 self.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
 self.backgroundColor=NSColor.clearColor;self.opaque=NO;self.hasShadow=YES;
 self.contentView=[[Wave alloc]initWithFrame:self.contentView.bounds];
 }return self;
}
-(void)start{
 NSRect r=NSScreen.mainScreen.visibleFrame;
 [self setFrameOrigin:NSMakePoint(round(NSMidX(r)-68),NSMinY(r)+24)];
 [(Wave*)self.contentView start];[self orderFrontRegardless];
}
-(void)stop{[(Wave*)self.contentView stop];[self orderOut:nil];}
@end
