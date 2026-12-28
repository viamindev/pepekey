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
 [self show:@"Загрузка модели…"];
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
 if(mic)[self row:@"Остановить запись" tag:9 checked:NO].image=[NSImage imageWithSystemSymbolName:@"stop.fill" accessibilityDescription:nil];
 if(!AXIsProcessTrusted()&&(flag(@"live")||flag(@"paste")))[self row:@"Разрешить ввод…" tag:12 checked:NO];
 if([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]==AVAuthorizationStatusDenied)[self row:@"Разрешить микрофон…" tag:14 checked:NO];
 if(!key)[self row:@"Сочетание занято" tag:0 checked:NO];
 [m addItem:NSMenuItem.separatorItem];
 [self row:@"Русский" tag:1 checked:!flag(@"en")];
 [self row:@"English" tag:2 checked:flag(@"en")];
 [m addItem:NSMenuItem.separatorItem];
 [self row:@"Удержание" tag:3 checked:!flag(@"toggle")];
 [self row:@"Переключатель" tag:4 checked:flag(@"toggle")];
 [self row:[@"Клавиши     " stringByAppendingString:[D stringForKey:@"label"]] tag:5 checked:NO];
 [m addItem:NSMenuItem.separatorItem];
 [self row:@"Фокус на голосе" tag:13 checked:flag(@"focus")].enabled=!mic&&!busy&&!waiting;
 [self row:@"Звуковые сигналы" tag:6 checked:flag(@"sound")];
 [self row:@"Проверить звук" tag:11 checked:NO].enabled=!mic&&!busy;
 [self row:@"Ввод в реальном времени" tag:8 checked:flag(@"live")];
 [self row:@"Автовставка после записи" tag:7 checked:flag(@"paste")&&!flag(@"live")];
 [m addItem:NSMenuItem.separatorItem];
 [self row:@"Выйти" tag:10 checked:NO];
 NSString *version=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
 NSMenuItem *footer=[self row:[@"Версия " stringByAppendingString:version] tag:0 checked:NO];
 footer.attributedTitle=[[NSAttributedString alloc] initWithString:footer.title attributes:@{
 NSFontAttributeName:[NSFont systemFontOfSize:NSFont.smallSystemFontSize],
 NSForegroundColorAttributeName:NSColor.secondaryLabelColor}];
}
-(void)selectRow:(NSMenuItem*)i{
 switch(i.tag){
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
 [self show:@"Нужен Универсальный доступ"];
 }
 break;}
 case 7:{
 BOOL enable=flag(@"live")||!flag(@"paste");[D setBool:NO forKey:@"live"];
 [D setBool:enable forKey:@"paste"];
 if(enable&&!AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES}))
 [self show:@"Нужен Универсальный доступ"];
 break;}
 case 9:[self stop];break;
 case 10:[NSApp terminate:nil];break;
 }
}
-(void)shortcut{
 waiting=YES;
 NSAlert *a=[NSAlert new];a.messageText=@"Нажмите сочетание клавиш";
 a.informativeText=@"Используйте ⌃, ⌥ или ⌘ вместе с буквой, цифрой или пробелом.";
 [a addButtonWithTitle:@"Отмена"];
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
 a.informativeText=@"Сочетание занято. Попробуйте другое.";NSBeep();return nil;}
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
 waiting=YES;[self show:@"Доступ к микрофону"];
 [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL ok){
 dispatch_async(dispatch_get_main_queue(),^{self->waiting=NO;[self show:ok?@"Нажмите сочетание ещё раз":@"Нет доступа к микрофону"];});}];return;}
 if(status!=AVAuthorizationStatusAuthorized){[self show:@"Нет доступа к микрофону"];return;}
 target=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
 streaming=flag(@"live");
 if(streaming&&!AXIsProcessTrusted()&&!requestedAccess){
 requestedAccess=YES;
 AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES});
 [self show:@"Разрешите Универсальный доступ"];return;
 }
 attempted=NO;
 live=nil;
 begin_session(flag(@"en"),flag(@"focus"));mic=microphone();
 if(!mic){busy=YES;failed=YES;end_session();[self show:@"Микрофон недоступен"];return;}
 if(!wave)wave=[Listening new];[wave start];
 if(flag(@"sound"))playTone(on);
 if(streaming)live=[[Live alloc]initWithPID:target];
 [self show:streaming&&!live?@"Запись · Итог в буфер":@"Идёт запись"];
 limit=[NSTimer scheduledTimerWithTimeInterval:300 repeats:NO block:^(NSTimer*t){[self stop];}];
}
-(void)sleep:(NSNotification*)n{[self stop];edge(false,false,false);}
-(void)stop{
 if(!mic)return;
 [wave stop];[limit invalidate];limit=nil;close_microphone(mic);mic=NULL;busy=YES;
 end_session();if(flag(@"sound"))playTone(off);[self show:@"Распознаю…"];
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
 if(live&&![live deliver:s final:NO]){live=nil;[self show:@"Ввод приостановлен · Итог в буфер"];}
 }
 return;
 }


 if(code<0){failed=YES;ready=NO;[self stop];[self show:@"Ошибка модели"];if(test){NSLog(@"%@",s);exit(1);}return;}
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
 NSMenuItem *footer=tray.menu.itemArray.lastObject;
 NSLog(@"Footer: %@",footer.attributedTitle.string);
 if(footer.enabled||![footer.attributedTitle.string hasPrefix:@"Версия "])exit(9);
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
 [self show:@"Готово"];
 if(!flag(@"welcome14")){
 [D setBool:YES forKey:@"welcome14"];
 waiting=YES;
 BOOL ru=[NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"];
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
 if(failed){failed=NO;[self show:@"Микрофон недоступен"];return;}
 BOOL unverified=live.appendOnly;
 BOOL inserted=streaming&&[live deliver:s final:YES];live=nil;
 if(inserted&&s.length&&!unverified){[self show:@"Готово"];return;}
 if(!s.length){[self show:@"Речь не распознана"];return;}
 NSPasteboard *p=NSPasteboard.generalPasteboard;[p prepareForNewContentsWithOptions:NSPasteboardContentsCurrentHostOnly];[p setString:s forType:NSPasteboardTypeString];[p setData:[NSData data] forType:@"org.nspasteboard.ConcealedType"];
 if(unverified&&inserted){[self show:@"Ввод с клавиатуры · Копия в буфере"];return;}
 [self show:streaming&&!AXIsProcessTrusted()?@"Скопировано · Нужен Универсальный доступ":@"Скопировано"];
 if(!streaming&&flag(@"paste")&&AXIsProcessTrusted()&&target>0&&target==NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier&&target!=getpid()){
 for(int i=0;i<2;i++){CGEventRef e=CGEventCreateKeyboardEvent(NULL,kVK_ANSI_V,!i);if(e){CGEventSetFlags(e,kCGEventFlagMaskCommand);CGEventPostToPid(target,e);CFRelease(e);}}
 [self show:@"Готово"];
 }
}
@end
int main(){@autoreleasepool{[NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];app=[Menu new];NSApp.delegate=app;[NSApp run];}return 0;}
