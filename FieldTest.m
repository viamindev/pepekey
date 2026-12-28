#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <AVFoundation/AVFoundation.h>
#import "Live.h"
#import <WebKit/WebKit.h>
#import "Wave.h"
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
 w.title=@"VoxKey · Тест ввода";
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
 @try{
 pid_t pid=child.processIdentifier;
 Live *l=nil;
 for(int i=0;i<35&&!l;i++){spin(0.1);l=[[Live alloc]initWithPID:pid];}
 if(!l){NSLog(@"Fixture focus unavailable");return 4;}
 Listening *wave=[Listening new];[wave start];spin(0.3);
 if(wave.isKeyWindow||![l matches:@""]||!wave.visible)return 5;
 NSLog(@"Wave visible, focus preserved, native keyboard mode %d",l.keyboard);
 for(NSString *s in @[@"Это тест",@"Это проверка.",@"Это проверка. Hello"]){
 if(![l update:s]){NSLog(@"AX failed on %@",s);return 6;}spin(0.1);
 }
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
 if(![l matches:[base stringByAppendingString:@" раз два"]])return 11;
 NSString *expected=[base stringByAppendingString:@" раз два три четыре."];
 if(![l deliver:expected final:YES])return 12;spin(0.1);
 if(![l matches:expected])return 13;
 NSLog(@"Append-only partials and final verified");
 [wave stop];if(wave.visible||[(Wave*)wave.contentView tick])return 8;
 NSLog(@"Field verified after 6 edits; wave hidden, timer stopped");status=0;
 }@finally{[child terminate];}
 return status;
}}
