// Standalone AppKit test. Uses synthetic meter values and isolated preferences.
#import <Cocoa/Cocoa.h>
#import "Wave.h"
#include <assert.h>

static float level;
float speech_level(void){return level;}
static void spin(double seconds){
 [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface TestWave:Wave
-(PepeMotion)currentPose;
-(NSData*)snapshot;
@end
@implementation TestWave
-(PepeMotion)currentPose{return pose;}
-(NSData*)snapshot {
 NSBitmapImageRep *image=[self bitmapImageRepForCachingDisplayInRect:self.bounds];
 [self cacheDisplayInRect:self.bounds toBitmapImageRep:image];
 assert([image colorAtX:image.pixelsWide/2 y:image.pixelsHigh/2].alphaComponent>.95);
 assert([image colorAtX:0 y:0].alphaComponent<.05);
 return [NSData dataWithBytes:image.bitmapData length:image.bytesPerRow*image.pixelsHigh];
}
@end

int main(void){@autoreleasepool{
 PepeMotion p={0};
 for(int i=0;i<30;i++)advancePepe(&p,1./30,.12,false);
 assert(p.gaze==0 && p.beat==0);
 for(int i=0;i<9;i++)advancePepe(&p,1./30,.61,false);
 assert(p.gaze==1 && p.beat>0);
 advancePepe(&p,.10,0,false);
 assert(p.gaze==1);
 for(int i=0;i<20;i++)advancePepe(&p,1./30,0,false);
 assert(p.gaze==0 && p.beat==0);
 assert(pepeKeys(.20,1).right==1 && pepeKeys(.46,1).space==1);
 assert(pepeKeys(.70,1).inner==1 && pepeKeys(.91,1).left==1);
 p=(PepeMotion){0};
 for(int i=0;i<30;i++)advancePepe(&p,.1,.7,true);
 assert(p.gaze==1 && p.beat==0 && p.idle==0);
 for(int i=0;i<7;i++)advancePepe(&p,.1,0,true);
 assert(p.gaze==1);
 for(int i=0;i<5;i++)advancePepe(&p,.1,0,true);
 assert(p.gaze==0);
 [NSApplication sharedApplication];
 [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
 [NSApp finishLaunching];
 assert(![NSBundle.mainBundle.bundleIdentifier isEqual:@"agency.viamind.local.tinyasr.menu"]);
 NSUserDefaults *defaults=NSUserDefaults.standardUserDefaults;
 Listening *indicator=[Listening new];
 TestWave *view=[[TestWave alloc]initWithFrame:indicator.contentView.bounds];
 indicator.contentView=view;
 for(NSNumber *wave in @[@NO,@YES,@NO]){
  [defaults setBool:wave.boolValue forKey:@"ribbonIndicator"];
  [indicator start];spin(.32);
  assert(view.pepe!=wave.boolValue && indicator.visible && view.tick.valid);
  assert(!indicator.canBecomeKeyWindow && !indicator.isKeyWindow && indicator.ignoresMouseEvents);
  assert(view.bounds.size.width==(wave.boolValue?RIBBON_POINT_WIDTH:116));
  assert(indicator.hasShadow==wave.boolValue);
  NSData *idle=view.pepe?[view snapshot]:nil;
  level=.27;spin(.45);
  if(view.pepe){
   assert(view.currentPose.gaze==1);
   if(!NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion)assert(view.currentPose.beat>0);
   assert(![idle isEqual:[view snapshot]]);
  }
  level=0;spin(NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion?1.3:.6);
  assert(view.currentPose.gaze==0 && view.currentPose.beat==0);
  [indicator stop];spin(.32);
  assert(!indicator.visible && !view.tick);
 }
 [defaults removeObjectForKey:@"ribbonIndicator"];
 NSLog(@"Pepe → Wave → Pepe, reduced motion, key timing, focus and shutdown OK");
 return 0;
}}
