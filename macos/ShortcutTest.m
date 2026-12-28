// Build as a separate executable. Its preference domain is isolated from PepeKey.
#define main applicationEntry
#import "Menu.m"
#undef main
#include <assert.h>

static void clickPicker(BOOL cancel,BOOL keyboard){
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,150*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
  NSWindow *window=NSApp.modalWindow;
  assert(window);
  NSMutableArray *views=[NSMutableArray arrayWithObject:window.contentView];
  ShortcutPicker *picker=nil;
  while(views.count){
   NSView *v=views.lastObject;[views removeLastObject];
   if([v isKindOfClass:ShortcutPicker.class]){picker=(ShortcutPicker*)v;break;}
   [views addObjectsFromArray:v.subviews];
  }
  assert(picker);
  if(keyboard){
   NSEvent *e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagOption|NSEventModifierFlagControl|NSEventModifierFlagShift timestamp:0 windowNumber:window.windowNumber context:nil characters:@"v" charactersIgnoringModifiers:@"v" isARepeat:NO keyCode:kVK_ANSI_V];
   [NSApp sendEvent:e];
   assert(picker.code==kVK_ANSI_V&&picker.mods==(controlKey|optionKey|shiftKey));
  }else{
   [picker.buttons[1] performClick:nil];[picker.buttons[3] performClick:nil];
   NSLog(@"Picker label %@ enabled %d",picker.label,picker.save.enabled);
   assert(picker.save.enabled&&[picker.label isEqual:@"⌃⌘Space"]);
  }
  if(cancel)[NSApp stopModalWithCode:NSAlertSecondButtonReturn];
  else [picker.save performClick:nil];
 });
 [app shortcut];
}
int main(void){@autoreleasepool{
 [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
 [NSApp finishLaunching];
 assert(![NSBundle.mainBundle.bundleIdentifier isEqual:@"agency.viamind.local.tinyasr.menu"]);
 [D setInteger:kVK_Space forKey:@"code"];[D setInteger:controlKey|optionKey forKey:@"mods"];[D setObject:@"⌃⌥Space" forKey:@"label"];
 app=[Menu new];[app showRU:@"Готово" en:@"Ready"];
 clickPicker(YES,NO);
 assert([[D stringForKey:@"label"] isEqual:@"⌃⌥Space"]);
 clickPicker(NO,NO);
 assert([[D stringForKey:@"label"] isEqual:@"⌃⌘Space"]);
 clickPicker(NO,YES);
 assert([D integerForKey:@"code"]==kVK_ANSI_V&&[D integerForKey:@"mods"]==(controlKey|optionKey|shiftKey));
 [D setInteger:255 forKey:@"code"];[D setObject:@"⌃⌥⇧Я" forKey:@"label"];
 NSButton *save=[NSButton new];
 ShortcutPicker *legacy=[[ShortcutPicker alloc]initWithSave:save];
 assert([legacy.label isEqual:@"⌃⌥⇧Я"]);
 [legacy selectCode:kVK_ANSI_Semicolon mods:controlKey];
 assert(legacy.code==kVK_ANSI_Semicolon&&save.enabled);
 [legacy selectCode:kVK_ANSI_Keypad7 mods:cmdKey];
 assert([legacy.label isEqual:@"⌘Num 7"]);
 [legacy selectCode:kVK_F8 mods:0];assert([legacy.label isEqual:@"F8"]&&save.enabled);
 [app applicationWillTerminate:[NSNotification notificationWithName:NSApplicationWillTerminateNotification object:NSApp]];
 for(NSString *k in @[@"code",@"mods",@"label"])[D removeObjectForKey:k];
 NSLog(@"Shortcut cancel, symbolic shortcut, mouse selection, keyboard capture and rebinding OK");
 return 0;
}}
