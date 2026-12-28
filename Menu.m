#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <AVFoundation/AVFoundation.h>
extern void initialize(const char*,void(*)(int,const char*));
extern void begin_session(bool,bool),samples(const float*,size_t),end_session(void);
extern int edge(bool,bool,bool);
extern void *microphone(void);
extern void close_microphone(void*);
#import "Live.h"
#import "Wave.h"
#define D NSUserDefaults.standardUserDefaults
#define flag(k) [D boolForKey:k]
@interface Menu:NSObject<NSApplicationDelegate,NSMenuDelegate>{
 NSStatusItem *tray;
 EventHotKeyRef key;
 void *mic;
 BOOL ready,busy,waiting,failed;
 NSTimer *limit;
 pid_t target;
 NSString *note,*test;
 int stage;
 double started;
 AVAudioPlayer *on,*off;
 Live *live;
 BOOL streaming;
 BOOL requestedAccess,attempted;
 Listening *wave;
 NSInteger drafts;
 NSMutableString *simulated;
}
-(void)press:(BOOL)down;
-(void)result:(int)code text:(NSString*)text;
@end
static Menu *app;
static NSString *testLanguage;
static BOOL russianUI(void){
 NSString *lang=testLanguage?:[D stringForKey:@"interfaceLanguage"];
 if([lang isEqual:@"ru"]||[lang isEqual:@"en"])return [lang isEqual:@"ru"];
 return [NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"];
}
static NSString *UI(NSString *ru,NSString *en){return russianUI()?ru:en;}
static OSStatus handle(EventHandlerCallRef handler,EventRef e,void *ctx){
 [app press:GetEventKind(e)==kEventHotKeyPressed];return noErr;
}
static NSString *latest;
static BOOL pending, testing;
static void report(int code,const char *s){
 NSString *text=[NSString stringWithUTF8String:s];
 if(code==2&&!testing){
 @synchronized(app){latest=text;if(pending)return;pending=YES;}
 dispatch_async(dispatch_get_main_queue(),^{
 NSString *value;
 @synchronized(app){value=latest;latest=nil;pending=NO;}
 [app result:2 text:value];
 });
 return;
 }
 dispatch_async(dispatch_get_main_queue(),^{[app result:code text:text];});
}
@implementation Menu
-(BOOL)bind:(UInt32)c mods:(UInt32)m {
 EventHotKeyRef next=NULL;
 if(RegisterEventHotKey(c,m,(EventHotKeyID){'TASR',1},GetApplicationEventTarget(),0,&next)!=noErr)return NO;
 if(key)UnregisterEventHotKey(key);
 key=next;return YES;
}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
 NSArray *args=NSProcessInfo.processInfo.arguments;
 if(args.count==3 && [args[1] isEqual:@"--test"])test=args[2];
 testing=test!=nil;
 [D registerDefaults:@{@"code":@49,@"mods":@(controlKey|optionKey),@"label":@"⌃⌥Space",@"focus":@YES,@"sound":@YES,@"live":@YES}];
 tray=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
 tray.menu=[NSMenu new];tray.menu.delegate=self;
 tray.menu.autoenablesItems=NO;
 on=tone(YES);off=tone(NO);
 EventTypeSpec events[]={{kEventClassKeyboard,kEventHotKeyPressed},{kEventClassKeyboard,kEventHotKeyReleased}};
 if(InstallApplicationEventHandler(handle,2,events,NULL,NULL)==noErr)
 [self bind:[D integerForKey:@"code"] mods:[D integerForKey:@"mods"]];
 [self show:UI(@"Загрузка модели…", @"Loading model…")];
 [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(sleep:) name:NSWorkspaceWillSleepNotification object:nil];
 initialize([NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"models"].fileSystemRepresentation,report);
}
-(void)show:(NSString*)s{
 note=s;
 NSString *symbol=mic?@"record.circle.fill":failed||!key?@"exclamationmark.triangle":busy||!ready?@"ellipsis.circle":@"waveform";
 tray.button.image=[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:@"VoxKey"];
 tray.button.contentTintColor=mic?NSColor.systemRedColor:nil;
 tray.button.toolTip=[NSString stringWithFormat:@"VoxKey  ·  %@  ·  %@",note,[D stringForKey:@"label"]];
}
-(NSMenuItem*)row:(NSString*)title tag:(NSInteger)t checked:(BOOL)check{
 NSMenuItem *i=[[NSMenuItem alloc]initWithTitle:title action:t?@selector(selectRow:):NULL keyEquivalent:@""];
 i.target=self;i.tag=t;i.state=check;i.enabled=t && ((!mic&&!busy&&!waiting)||t>=9);
 [tray.menu addItem:i];return i;
}
-(void)menuNeedsUpdate:(NSMenu*)m{
 [m removeAllItems];
 [self row:[@"VoxKey   ·   " stringByAppendingString:note] tag:0 checked:NO];
 if(mic)[self row:UI(@"Остановить запись", @"Stop recording") tag:9 checked:NO].image=[NSImage imageWithSystemSymbolName:@"stop.fill" accessibilityDescription:nil];
 if(!AXIsProcessTrusted()&&(flag(@"live")||flag(@"paste")))[self row:UI(@"Разрешить ввод…", @"Allow typing…") tag:12 checked:NO];
 if([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]==AVAuthorizationStatusDenied)[self row:UI(@"Разрешить микрофон…", @"Allow microphone…") tag:14 checked:NO];
 if(!key)[self row:UI(@"Сочетание занято", @"Shortcut unavailable") tag:0 checked:NO];
 [m addItem:NSMenuItem.separatorItem];
 [self row:UI(@"Язык диктовки",@"Dictation language") tag:0 checked:NO];
 [self row:@"Русский" tag:1 checked:!flag(@"en")];
 [self row:@"English" tag:2 checked:flag(@"en")];
 [m addItem:NSMenuItem.separatorItem];
 [self row:UI(@"Удержание", @"Hold to talk") tag:3 checked:!flag(@"toggle")];
 [self row:UI(@"Переключатель", @"Toggle recording") tag:4 checked:flag(@"toggle")];
 [self row:[UI(@"Клавиши     ", @"Shortcut      ") stringByAppendingString:[D stringForKey:@"label"]] tag:5 checked:NO];
 [m addItem:NSMenuItem.separatorItem];
 [self row:UI(@"Фокус на голосе", @"Voice focus") tag:13 checked:flag(@"focus")].enabled=!mic&&!busy&&!waiting;
 [self row:UI(@"Звуковые сигналы", @"Sound cues") tag:6 checked:flag(@"sound")];
 [self row:UI(@"Проверить звук", @"Test sound") tag:11 checked:NO].enabled=!mic&&!busy;
 [self row:UI(@"Ввод в реальном времени", @"Live typing") tag:8 checked:flag(@"live")];
 [self row:UI(@"Автовставка после записи", @"Paste after recording") tag:7 checked:flag(@"paste")&&!flag(@"live")];
 [m addItem:NSMenuItem.separatorItem];
 NSMenuItem *language=[self row:UI(@"Язык интерфейса",@"Interface language") tag:15 checked:NO];
 language.enabled=!mic&&!busy&&!waiting;
 language.action=NULL;
 NSMenu *choices=[NSMenu new];
 for(NSInteger tag=16;tag<=17;tag++){
 NSMenuItem *choice=[choices addItemWithTitle:tag==16?@"Русский":@"English" action:@selector(selectRow:) keyEquivalent:@""];
 choice.tag=tag;choice.target=self;choice.state=(tag==16)==russianUI();
 }
 language.submenu=choices;
 [self row:UI(@"Выйти", @"Quit") tag:10 checked:NO];
 NSString *version=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
 NSMenuItem *footer=[self row:[UI(@"Версия ", @"Version ") stringByAppendingString:version] tag:0 checked:NO];
 footer.attributedTitle=[[NSAttributedString alloc] initWithString:footer.title attributes:@{
 NSFontAttributeName:[NSFont systemFontOfSize:NSFont.smallSystemFontSize],
 NSForegroundColorAttributeName:NSColor.secondaryLabelColor}];
}
-(void)selectRow:(NSMenuItem*)i{
 switch(i.tag){
 case 16:case 17:{
 NSString *lang=i.tag==16?@"ru":@"en";
 if(testing)testLanguage=lang;else [D setObject:lang forKey:@"interfaceLanguage"];
 [self show:failed?UI(@"Ошибка модели",@"Model error"):ready?UI(@"Готово",@"Ready"):UI(@"Загрузка модели…",@"Loading model…")];break;}

 case 14:[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone"]];break;
 case 12:[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];break;
 case 1:case 2:[D setBool:i.tag==2 forKey:@"en"];break;
 case 3:case 4:[D setBool:i.tag==4 forKey:@"toggle"];break;
 case 5:[self shortcut];break;
 case 13:[D setBool:!flag(@"focus") forKey:@"focus"];break;
 case 6:[D setBool:!flag(@"sound") forKey:@"sound"];break;
 case 11:{
 playTone(on);
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,450*NSEC_PER_MSEC),dispatch_get_main_queue(),^{playTone(self->off);});
 break;}
 case 8:{
 BOOL enable=!flag(@"live");[D setBool:NO forKey:@"paste"];[D setBool:enable forKey:@"live"];
 if(enable){
 if(!AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES}))
 [self show:UI(@"Нужен Универсальный доступ", @"Accessibility access required")];
 }
 break;}
 case 7:{
 BOOL enable=flag(@"live")||!flag(@"paste");[D setBool:NO forKey:@"live"];
 [D setBool:enable forKey:@"paste"];
 if(enable&&!AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES}))
 [self show:UI(@"Нужен Универсальный доступ", @"Accessibility access required")];
 break;}
 case 9:[self stop];break;
 case 10:[NSApp terminate:nil];break;
 }
}
-(void)shortcut{
 waiting=YES;
 NSAlert *a=[NSAlert new];a.messageText=UI(@"Нажмите сочетание клавиш", @"Press a shortcut");
 a.informativeText=UI(@"Используйте ⌃, ⌥ или ⌘ вместе с буквой, цифрой или пробелом.", @"Use ⌃, ⌥ or ⌘ with a letter, number or Space.");
 [a addButtonWithTitle:UI(@"Отмена", @"Cancel")];
 id monitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent *e){
 if(e.keyCode==53){[NSApp abortModal];return nil;}
 NSUInteger f=e.modifierFlags;UInt32 m=0;NSMutableString *label=[NSMutableString new];
 if(f&NSEventModifierFlagControl){m|=controlKey;[label appendString:@"⌃"];}
 if(f&NSEventModifierFlagOption){m|=optionKey;[label appendString:@"⌥"];}
 if(f&NSEventModifierFlagShift){m|=shiftKey;[label appendString:@"⇧"];}
 if(f&NSEventModifierFlagCommand){m|=cmdKey;[label appendString:@"⌘"];}
 NSString *s=e.charactersIgnoringModifiers.uppercaseString;
 if(!(m&~shiftKey)||!s.length||(e.keyCode!=49&&[s rangeOfCharacterFromSet:NSCharacterSet.alphanumericCharacterSet].location==NSNotFound)){NSBeep();return nil;}
 [label appendString:e.keyCode==49?@"Space":s];
 if(!(self->key&&e.keyCode==[D integerForKey:@"code"]&&m==[D integerForKey:@"mods"])&&![self bind:e.keyCode mods:m]){
 a.informativeText=UI(@"Сочетание занято. Попробуйте другое.", @"That shortcut is in use. Try another one.");NSBeep();return nil;}
 [D setInteger:e.keyCode forKey:@"code"];[D setInteger:m forKey:@"mods"];[D setObject:label forKey:@"label"];
 [NSApp abortModal];return nil;
 }];
 [NSApp activateIgnoringOtherApps:YES];[a runModal];[NSEvent removeMonitor:monitor];waiting=NO;[self show:note];
}
-(void)press:(BOOL)down{
 if(test)return;
 int action=edge(down,flag(@"toggle"),mic!=NULL);
 if(action<0){[self stop];return;}
 if(action!=1||!ready||busy||waiting)return;
 AVAuthorizationStatus status=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
 if(status==AVAuthorizationStatusNotDetermined){
 waiting=YES;[self show:UI(@"Доступ к микрофону", @"Microphone access")];
 [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL ok){
 dispatch_async(dispatch_get_main_queue(),^{self->waiting=NO;[self show:ok?UI(@"Нажмите сочетание ещё раз", @"Press the shortcut again"):UI(@"Нет доступа к микрофону", @"Microphone access denied")];});}];return;}
 if(status!=AVAuthorizationStatusAuthorized){[self show:UI(@"Нет доступа к микрофону", @"Microphone access denied")];return;}
 target=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
 streaming=flag(@"live");
 if(streaming&&!AXIsProcessTrusted()&&!requestedAccess){
 requestedAccess=YES;
 AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES});
 [self show:UI(@"Разрешите Универсальный доступ", @"Allow Accessibility access")];return;
 }
 attempted=NO;
 live=nil;
 begin_session(flag(@"en"),flag(@"focus"));mic=microphone();
 if(!mic){busy=YES;failed=YES;end_session();[self show:UI(@"Микрофон недоступен", @"Microphone unavailable")];return;}
 if(!wave)wave=[Listening new];[wave start];
 if(flag(@"sound"))playTone(on);
 if(streaming)live=[[Live alloc]initWithPID:target];
 [self show:streaming&&!live?UI(@"Запись · Итог в буфер", @"Recording · Copy to clipboard"):UI(@"Идёт запись", @"Recording")];
 limit=[NSTimer scheduledTimerWithTimeInterval:300 repeats:NO block:^(NSTimer*t){[self stop];}];
}
-(void)sleep:(NSNotification*)n{[self stop];edge(false,false,false);}
-(void)stop{
 if(!mic)return;
 [wave stop];[limit invalidate];limit=nil;close_microphone(mic);mic=NULL;busy=YES;
 end_session();if(flag(@"sound"))playTone(off);[self show:UI(@"Распознаю…", @"Transcribing…")];
}
-(void)applicationWillTerminate:(NSNotification*)n{if(key)UnregisterEventHotKey(key);close_microphone(mic);}
-(void)result:(int)code text:(NSString*)s{
 if(code==2){
 if(test){
 if(!drafts++)NSLog(@"First partial %@",s);
 NSUInteger prefix=commonPrefix(simulated,s);
 [simulated replaceCharactersInRange:NSMakeRange(prefix,simulated.length-prefix) withString:[s substringFromIndex:prefix]];
 if(![simulated isEqual:s])exit(5);
 }else if(streaming&&mic){
 if(!attempted&&!live&&target==NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier)live=[[Live alloc]initWithPID:target];
 if(live)attempted=YES;
 if(live&&![live deliver:s final:NO]){live=nil;[self show:UI(@"Ввод приостановлен · Итог в буфер", @"Typing paused · Copy to clipboard")];}
 }
 return;
 }


 if(code<0){failed=YES;ready=NO;[self stop];[self show:UI(@"Ошибка модели", @"Model error")];if(test){NSLog(@"%@",s);exit(1);}return;}
 ready=YES;busy=NO;
 if(test){
 if(stage){
 NSLog(@"drafts=%ld",(long)drafts);
 if(!drafts)exit(4);
 NSUInteger prefix=commonPrefix(simulated,s);
 [simulated replaceCharactersInRange:NSMakeRange(prefix,simulated.length-prefix) withString:[s substringFromIndex:prefix]];
 if(![simulated isEqual:s])exit(5);
 }else if(!on||!off||on.duration<0.15||off.duration<0.15)exit(6);
 simulated=[NSMutableString new];drafts=0;
 [self menuNeedsUpdate:tray.menu];
 BOOL enBefore=flag(@"en");
 for(NSNumber *choice in @[@16,@17,@16]){
 NSMenuItem *item=[[[tray.menu itemWithTag:15] submenu] itemWithTag:choice.integerValue];
 if(!item||!item.enabled)exit(21);
 [self selectRow:item];[self menuNeedsUpdate:tray.menu];
 BOOL ru=choice.integerValue==16;
 if(![[tray.menu itemWithTag:10].title isEqual:ru?@"Выйти":@"Quit"]||
 ![tray.menu.itemArray.lastObject.attributedTitle.string hasPrefix:ru?@"Версия ":@"Version "]||
 ![[[tray.menu itemWithTag:15].submenu itemWithTag:choice.integerValue] state]||flag(@"en")!=enBefore)exit(22);
 }
 NSLog(@"UI ru -> en -> ru OK; dictation unchanged");
 NSMenuItem *footer=tray.menu.itemArray.lastObject;
 NSLog(@"Footer: %@",footer.attributedTitle.string);
 if(footer.enabled||![footer.attributedTitle.string hasPrefix:UI(@"Версия ", @"Version ")])exit(9);
 NSLog(@"stage=%d %@ %.3fs hotkey=%d rows=%ld",stage,s,stage?CFAbsoluteTimeGetCurrent()-started:0,key!=NULL,(long)tray.menu.numberOfItems);
 if(stage&&![s.lowercaseString containsString:stage==1?@"проверка":@"hello"])exit(2);
 if(stage==2){
 NSLog(@"AX trusted=%d",AXIsProcessTrusted());
 if(getenv("TINY_TEST_SOUND")){
 if(!playTone(on))exit(7);
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,450*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
 if(!playTone(self->off))exit(8);
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
 NSLog(@"Played both signals, AX trusted=%d", AXIsProcessTrusted());
 [NSApp terminate:nil];});
 });return;
 }
 [NSApp terminate:nil];return;}
 NSString *file=[test stringByAppendingPathComponent:stage?@"test-en.wav":@"test-ru.wav"];
 AVAudioFile *audio=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:file] error:nil];
 if(!audio||audio.processingFormat.sampleRate!=16000)exit(3);
 AVAudioPCMBuffer *b=[[AVAudioPCMBuffer alloc]initWithPCMFormat:audio.processingFormat frameCapacity:640];
 started=CFAbsoluteTimeGetCurrent();begin_session(stage++==1,!getenv("TINY_RAW"));
 while([audio readIntoBuffer:b error:nil]&&b.frameLength)samples(b.floatChannelData[0],b.frameLength);
 end_session();return;
 }
 if(!code){
 [self show:UI(@"Готово", @"Ready")];
 if(!flag(@"welcome14")){
 [D setBool:YES forKey:@"welcome14"];
 waiting=YES;
 BOOL ru=russianUI();
 NSAlert *a=[NSAlert new];a.messageText=ru?@"VoxKey в строке меню":@"VoxKey is in your menu bar";
 NSString *help=ru?@"Диктовка: %@. Настройки доступны по значку волны. Для ввода в другие приложения разрешите управление в настройках конфиденциальности. При первой диктовке разрешите микрофон и нажмите сочетание ещё раз.":@"Dictate with %@. Click the waveform to adjust settings. Allow Accessibility under Privacy & Security to type into other apps. On first dictation, allow the microphone and press the shortcut again.";
 a.informativeText=[NSString stringWithFormat:help,key?[D stringForKey:@"label"]:(ru?@"выберите свободное сочетание":@"choose an available shortcut")];
 BOOL needsAccess=!AXIsProcessTrusted();
 if(needsAccess)[a addButtonWithTitle:ru?@"Настроить ввод":@"Set up typing"];
 [a addButtonWithTitle:ru?@"Закрыть":@"Close"];
 [NSApp activateIgnoringOtherApps:YES];
 if([a runModal]==NSAlertFirstButtonReturn&&needsAccess){
 AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES});
 }
 waiting=NO;
 }
 return;
 }
 if(failed){failed=NO;[self show:UI(@"Микрофон недоступен", @"Microphone unavailable")];return;}
 BOOL unverified=live.appendOnly;
 BOOL inserted=streaming&&[live deliver:s final:YES];live=nil;
 if(inserted&&s.length&&!unverified){[self show:UI(@"Готово", @"Ready")];return;}
 if(!s.length){[self show:UI(@"Речь не распознана", @"No speech detected")];return;}
 NSPasteboard *p=NSPasteboard.generalPasteboard;[p prepareForNewContentsWithOptions:NSPasteboardContentsCurrentHostOnly];[p setString:s forType:NSPasteboardTypeString];[p setData:[NSData data] forType:@"org.nspasteboard.ConcealedType"];
 if(unverified&&inserted){[self show:UI(@"Ввод с клавиатуры · Копия в буфере", @"Typed · Copied to clipboard")];return;}
 [self show:streaming&&!AXIsProcessTrusted()?UI(@"Скопировано · Нужен Универсальный доступ", @"Copied · Accessibility access required"):UI(@"Скопировано", @"Copied")];
 if(!streaming&&flag(@"paste")&&AXIsProcessTrusted()&&target>0&&target==NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier&&target!=getpid()){
 for(int i=0;i<2;i++){CGEventRef e=CGEventCreateKeyboardEvent(NULL,kVK_ANSI_V,!i);if(e){CGEventSetFlags(e,kCGEventFlagMaskCommand);CGEventPostToPid(target,e);CFRelease(e);}}
 [self show:UI(@"Готово", @"Ready")];
 }
}
@end
int main(){@autoreleasepool{[NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];app=[Menu new];NSApp.delegate=app;[NSApp run];}return 0;}
