#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
static NSPasteboard *privateBoard;
@interface NSPasteboard (Fixture)
+(NSPasteboard*)fixtureBoard;
@end
@implementation NSPasteboard (Fixture)
+(NSPasteboard*)fixtureBoard{return privateBoard;}
@end
#define generalPasteboard fixtureBoard
#define main appMain
#import "Menu.m"
#undef main
#undef generalPasteboard

// Exercise the real session callback without starting the mic or using the system clipboard.
@implementation Menu (Fixture)
-(BOOL)simulateStart:(pid_t)pid streaming:(BOOL)stream {
 target=pid;streaming=stream;ready=YES;mic=(void*)1;
 [self captureField];
 return fields!=nil||live!=nil;
}
-(BOOL)attached{return fields!=nil;}
-(void)simulateEnd:(NSString*)s {mic=NULL;[self freezeField];[self result:1 text:s];}
@end

static void spin(double seconds){
 [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
static NSString *value(id field){return attr((__bridge AXUIElementRef)field,kAXValueAttribute);}
static id tab(pid_t pid,id old,BOOL back){
 if(![old isEqual:focused(pid)])return nil;
 if(!postKey(pid,kVK_Tab,back?kCGEventFlagMaskShift:0,nil))return nil;
 for(int n=0;n<40;n++){
  spin(.025);
  id field=focused(pid);
  if(field&&![field isEqual:old]&&[value(field) isKindOfClass:NSString.class])return field;
 }
 return nil;
}
#define CHECK(x) if(!(x)){NSLog(@"Failed %s line %d, fixture active=%d",#x,__LINE__,NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==pid);return __LINE__;}
int main(int argc,char **argv){@autoreleasepool{
 [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];[NSApp finishLaunching];
 if(argc>1){
  NSWindow *win=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,350,112) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
  win.title=@"PepeKey · A ⇄ B";
  NSView *initial;
  if(getenv("WEB_TEST")){
   WKWebView *web=[[WKWebView alloc]initWithFrame:win.contentView.bounds];
   win.contentView=web;initial=web;
   [web loadHTMLString:@"<style>input{display:block;width:310px;margin:12px;padding:4px}</style><input placeholder='A' id='a'><input placeholder='B'><script>window.onload=()=>document.getElementById('a').focus()</script>" baseURL:nil];
  }else{
   NSTextField *a=[[NSTextField alloc]initWithFrame:NSMakeRect(16,65,315,28)];
   NSTextField *b=[[NSTextField alloc]initWithFrame:NSMakeRect(16,19,315,28)];
   a.placeholderString=@"A";b.placeholderString=@"B";
   [win.contentView addSubview:a];[win.contentView addSubview:b];a.nextKeyView=b;b.nextKeyView=a;initial=a;
  }
  [win center];[win makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[win makeFirstResponder:initial];
  [NSTimer scheduledTimerWithTimeInterval:12 repeats:NO block:^(NSTimer*t){[NSApp terminate:nil];}];
  [NSApp run];return 0;
 }
 if(!AXIsProcessTrusted())return 2;
 [D registerDefaults:@{@"paste":@YES,@"label":@"test"}];
 privateBoard=[NSPasteboard pasteboardWithUniqueName];
 NSTask *child=[NSTask new];child.executableURL=NSBundle.mainBundle.executableURL;child.arguments=@[@"fixture"];
 if(![child launchAndReturnError:nil])return 3;
 pid_t pid=child.processIdentifier;
 @try{
  FieldSession *sample=[FieldSession new];
  sample.boundary=@"«Ещё раз»";
  CHECK([[sample segment:@"еще раз — новая"] isEqual:@"новая"]);
  CHECK([[sample segment:@"«Еще раз» — «цитата»"] isEqual:@"«цитата»"]);
  CHECK([[sample segment:@"\"Еще раз\" \"new\""] isEqual:@"\"new\""]);
  CHECK([[sample segment:@"Еще раз. «\"Новая\" глава»"] isEqual:@"«\"Новая\" глава»"]);
  sample.boundary=@"Первая фраза.";
  CHECK([[sample segment:@"первая фраза, новая"] isEqual:@"новая"]);
  CHECK([sample segment:@"первая фразами"]==nil);
  CHECK([sample segment:@"Другая фраза"]==nil);
  CHECK([[sample segment:@"Первая фраза!"] isEqual:@""]);
  CHECK([[sample segment:@"Первая фраза. \""] isEqual:@""]);
  app=[Menu new];
  for(int n=0;n<45;n++){spin(.08);if([app simulateStart:pid streaming:YES]&&[value(focused(pid)) isEqual:@""]){spin(.25);break;}}
  CHECK([app simulateStart:pid streaming:YES]);
  id a=focused(pid);CHECK([value(a) isEqual:@""]);
  id before=tab(pid,a,NO);CHECK(before&&[value(before) isEqual:@""]);
  CHECK([a isEqual:tab(pid,before,YES)]);
  CHECK([app attached]);
  for(NSString *phrase in @[@"Первая",@"Первая фаза",@"Первая фраза сегодня",@"Первая фраза"]){
   [app result:2 text:phrase];spin(.18);
   CHECK([app attached]&&[value(a) isEqual:phrase]);
  }
  NSLog(@"Live: single word, revision and shorter draft visible before stop");
  CHECK([value(a) isEqual:@"Первая фраза"]);
  NSLog(@"A -> B -> A between callbacks with unchanged caret: next partial entered A");
  id b=tab(pid,a,NO);CHECK(b&&[value(b) isEqual:@""]);
  [app result:2 text:@"Первая фраза и вторая"];spin(.10);
  CHECK([app attached]&&[value(b) isEqual:@"и вторая"]&&[value(a) isEqual:@"Первая фраза"]);
  [app result:2 text:@"Первая фраза, и второй ответ"];spin(.10);
  CHECK([value(b) isEqual:@"и второй ответ"]&&[value(a) isEqual:@"Первая фраза"]);
  NSLog(@"%@ A -> B: correction only in B",getenv("WEB_TEST")?@"HTML":@"AppKit");
  CHECK([a isEqual:tab(pid,b,YES)]);
  [app result:2 text:@"Первая фраза и второй ответ, далее"];spin(.10);
  [app simulateEnd:@"Первая фраза и второй ответ, далее."];spin(.10);
  CHECK([value(a) isEqual:@"Первая фраза далее."]&&[value(b) isEqual:@"и второй ответ"]);
  CHECK(![privateBoard stringForType:NSPasteboardTypeString]);
  NSLog(@"B -> A: no duplication, no clipboard change");
  CHECK([app simulateStart:pid streaming:NO]);
  CHECK([b isEqual:tab(pid,a,NO)]);
  [app simulateEnd:@"Итог в буфер."];spin(.08);
  CHECK([[privateBoard stringForType:NSPasteboardTypeString] isEqual:@"Итог в буфер."]);
  CHECK([value(b) isEqual:@"и второй ответ"]&&[value(a) isEqual:@"Первая фраза далее."]);
  NSLog(@"After-recording mode: no paste into another field");
  [privateBoard clearContents];
  CHECK([a isEqual:tab(pid,b,YES)]);
  // Simulate a delayed final result after capture has stopped.
  Live *origin=[[Live alloc]initWithPID:pid];
  if(!origin){
   AXUIElementSetAttributeValue((__bridge AXUIElementRef)a,kAXSelectedTextRangeAttribute,
      (__bridge CFTypeRef)rangeValue([value(a) length],0));
   spin(.08);
  }
  CHECK([app simulateStart:pid streaming:YES]);
  [app freezeField];
  CHECK([b isEqual:tab(pid,a,NO)]);
  [app result:1 text:@"Поздний результат."];
  CHECK([[privateBoard stringForType:NSPasteboardTypeString] isEqual:@"Поздний результат."]);
  CHECK([value(b) isEqual:@"и второй ответ"]&&[value(a) isEqual:@"Первая фраза далее."]);
  NSLog(@"Focus change after stop: delayed result copied, both fields unchanged");
 }@finally{[child terminate];[privateBoard releaseGlobally];}
 return 0;
}}
