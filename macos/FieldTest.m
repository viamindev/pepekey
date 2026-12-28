#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <AVFoundation/AVFoundation.h>
#import "Live.h"
#import <WebKit/WebKit.h>
#import "Indicator.h"
float speech_level(void){return 0.65;}
static void spin(double seconds){
 [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
int main(int argc,char **argv){@autoreleasepool{
 [NSApplication sharedApplication];
 [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
 [NSApp finishLaunching];
 if(argc==2){
 NSWindow *w=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,410,80) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
 w.title=@"PepeKey · Тест ввода";
 NSTextField *field=[[NSTextField alloc]initWithFrame:NSMakeRect(20,25,370,28)];
 if(getenv("WEB_TEST")){
 WKWebView *web=[[WKWebView alloc]initWithFrame:w.contentView.bounds];
 w.contentView=web;
 [web loadHTMLString:@"<div id='box' role='textbox' contenteditable='true' style='width:380px;height:60px;border:1px solid grey'></div><script>window.onload=()=>document.getElementById('box').focus()</script>" baseURL:nil];
 [w center];[w makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[w makeFirstResponder:web];
 }else{
 [w.contentView addSubview:field];[w center];[w makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[w makeFirstResponder:field];}
 [NSTimer scheduledTimerWithTimeInterval:10 repeats:NO block:^(NSTimer*t){[NSApp terminate:nil];}];
 [NSApp run];return 0;
 }
 if(!AXIsProcessTrusted()){NSLog(@"test helper has no accessibility permission");return 2;}
 NSTask *child=[NSTask new];child.executableURL=NSBundle.mainBundle.executableURL;child.arguments=@[@"fixture"];
 if(![child launchAndReturnError:nil])return 3;
 int status=4;
 pid_t pid=child.processIdentifier;
 Live *l=nil;
 @try{
 // WebKit can expose a temporary focused element before the editor loads.
 for(int i=0;i<35&&!l;i++){
  spin(0.1);
  Live *candidate=[[Live alloc]initWithPID:pid];
  if(![candidate canPaste]||![candidate matches:@""])continue;
  spin(0.1);
  if([candidate canPaste]&&[candidate matches:@""])l=candidate;
 }
 if(!l){NSLog(@"Fixture focus unavailable");return 4;}
 Listening *indicator=[Listening new];[indicator start];spin(0.3);
 if(![l canPaste]||indicator.isKeyWindow||![l matches:@""]||!indicator.visible){NSLog(@"Failed focus check: paste=%d key=%d matches=%d visible=%d frontmost=%d secure=%d same=%d cursor=%ld",[l canPaste],indicator.isKeyWindow,[l matches:@""],indicator.visible,NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==pid,IsSecureEventInputEnabled(),[l.field isEqual:focused(pid)],(long)caret((__bridge AXUIElementRef)l.field));return 5;}
 NSLog(@"IndicatorView visible, focus preserved, native keyboard mode %d",l.keyboard);
 for(NSString *s in @[@"Это тест",@"Это проверка.",@"Это проверка. Hello"]){
 if(![l update:s]){NSLog(@"AX failed on %@, focused=%d cursor=%ld keyboard=%d foreground=%d",s,[l stillFocused],(long)caret((__bridge AXUIElementRef)l.field),l.keyboard,NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==pid);return 6;}spin(0.1);
 }
 if([l canPaste])return 14; // The cursor moved since recording started.
 l.keyboard=YES;
 for(NSString *s in @[@"Это проверка. Hello world",@"Это проверка. Hello there!",@"Это проверка. Hello there! Тест"]){
 if(![l update:s]){NSLog(@"Keyboard failed on %@",s);return 7;}spin(0.1);
 }
 l.appendOnly=YES;
 NSString *base=l.previous;
 for(NSString *suffix in @[@" раз два",@" раз два три",@" раз два три четыре"]){
 if(![l deliver:[base stringByAppendingString:suffix] final:NO])return 10;
 spin(0.1);
 }
 if(![l matches:base])return 11;
 if(![l deliver:[base stringByAppendingString:@" раз два"] final:YES])return 11;
 spin(.1);
 if(![l matches:[base stringByAppendingString:@" раз два"]])return 11;
 NSString *expected=[base stringByAppendingString:@" раз два три четыре."];
 if(![l deliver:expected final:YES])return 12;spin(0.1);
 if(![l matches:expected])return 13;
 NSLog(@"Append-only previews, committed text and final verified");
 Live *second=[[Live alloc]initWithPID:pid];
 second.appendOnly=YES;
 if(![second deliver:@"Новая фраза." final:YES])return 15;
 spin(0.1);
 if(![second matches:@" Новая фраза."])return 15;
 NSString *longText=[@"слово " stringByPaddingToLength:360 withString:@"слово " startingAtIndex:0];
 NSString *paragraphs=[longText stringByAppendingString:@"конец.\n\nДальше."];
 if(![keyboardText(paragraphs) isEqual:[longText stringByAppendingString:@"конец. Дальше."]])return 16;
 NSLog(@"Session spacing and paragraph normalization verified");
 [indicator stop];spin(0.35);if(indicator.visible||[(IndicatorView*)indicator.contentView tick])return 8;
 NSLog(@"Field verified after 6 edits; indicator hidden, timer stopped");status=0;
 }@finally{
 if(status&&l)NSLog(@"Failure: front=%d secure=%d sameField=%d sameWindow=%d cursor=%ld",NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==pid,IsSecureEventInputEnabled(),[l.field isEqual:focused(pid)],[l.window isEqual:attr((__bridge AXUIElementRef)l.field,kAXWindowAttribute)],(long)caret((__bridge AXUIElementRef)l.field));
 [child terminate];}
 return status;
}}
