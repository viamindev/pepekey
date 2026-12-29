#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <AVFoundation/AVFoundation.h>
extern void update_pepekey(uint32_t,void(*)(int));
extern void initialize(const char*,void(*)(int,const char*));
extern void begin_session(bool,bool),samples(const float*,size_t),end_session(void);
extern int edge(bool,bool,bool);
extern void *microphone(void);
extern void close_microphone(void*);
#import "Live.h"
#import "FieldSession.h"
#import "Indicator.h"
#import "../TrayIcon.h"
#import "Tones.h"
#import "Permissions.h"
#define D NSUserDefaults.standardUserDefaults
#define flag(k) [D boolForKey:k]
@interface Menu:NSObject<NSApplicationDelegate,NSMenuDelegate>{
 NSStatusItem *tray;
 EventHotKeyRef key;
 void *mic;
 BOOL ready,busy,waiting,failed;
 BOOL checking,installing,manualCheck;
 PermissionChange permissionChange;
 NSTimer *accessTimer;
 int available;
 pid_t target;
 NSString *noteRU,*noteEN,*test;
 int stage;
 double started;
 AVAudioPlayer *on,*off;
 Live *live;
 FieldSession *fields;
 BOOL streaming;
 BOOL copied;
 Listening *indicator;
 NSInteger drafts;
 NSMutableString *simulated;
}
-(void)press:(BOOL)down;
-(void)updateResult:(int)code;
-(void)requestMicrophone;
-(void)refreshStatus;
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
static NSString *shortcutLabel(void){
 NSString *label=[D stringForKey:@"label"];
 return russianUI()?[label stringByReplacingOccurrencesOfString:@"Space" withString:@"Пробел"]:label;
}
static BOOL systemShortcut(UInt32 code,UInt32 mods){
 CFArrayRef entries=NULL;
 if(CopySymbolicHotKeys(&entries)!=noErr)return NO;
 for(NSDictionary *entry in CFBridgingRelease(entries)){
  if([entry[(__bridge NSString*)kHISymbolicHotKeyEnabled] boolValue]&&
     [entry[(__bridge NSString*)kHISymbolicHotKeyCode] unsignedIntValue]==code&&
     [entry[(__bridge NSString*)kHISymbolicHotKeyModifiers] unsignedIntValue]==mods)return YES;
 }
 return NO;
}
#import "Shortcut.h"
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
static void updateReport(int code){
 dispatch_async(dispatch_get_main_queue(),^{[app updateResult:code];});
}
@implementation Menu
-(void)checkUpdates:(BOOL)manual {
 if(checking||installing||mic||busy||waiting||testing)return;
 installing=manual&&available>0;
 checking=YES;
 manualCheck=manual;
 if(installing){
  if(key){UnregisterEventHotKey(key);key=NULL;}
  [self refreshStatus];
 }
 update_pepekey(installing?available:0,updateReport);
}
-(void)updateResult:(int)code {
 if(code==-2){[NSApp terminate:nil];return;}
 if(installing){
  [self bind:[D integerForKey:@"code"] mods:[D integerForKey:@"mods"]];
 }
 checking=installing=NO;
 [self refreshStatus];
 available=code;
 if(!manualCheck||mic||busy||waiting)return;
 NSAlert *alert=[NSAlert new];
 alert.messageText=code<0?UI(@"Не удалось обновить PepeKey",@"Could not update PepeKey"):
   code==0?UI(@"Установлена последняя версия",@"PepeKey is up to date"):
   [NSString stringWithFormat:UI(@"Доступна версия %d.%d.%d",@"Version %d.%d.%d is available"),code>>16,(code>>8)&255,code&255];
 if(code<0)alert.informativeText=UI(@"Проверьте интернет и права на папку приложения. Попробуйте ещё раз.",@"Check your connection and app folder permissions, then try again.");
 [alert addButtonWithTitle:code>0?UI(@"Обновить и перезапустить",@"Update and restart"):@"OK"];
 if(code>0)[alert addButtonWithTitle:UI(@"Позже",@"Later")];
 [NSApp activateIgnoringOtherApps:YES];
 if([alert runModal]==NSAlertFirstButtonReturn&&code>0)[self checkUpdates:YES];
}

-(BOOL)bind:(UInt32)c mods:(UInt32)m {
 // The symbolic shortcut list is advisory. Only a registration failure blocks saving.
 EventHotKeyRef next=NULL;
 if(RegisterEventHotKey(c,m,(EventHotKeyID){'PEPE',1},GetApplicationEventTarget(),0,&next)!=noErr)return NO;
 if(key)UnregisterEventHotKey(key);
 key=next;return YES;
}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
 NSArray *args=NSProcessInfo.processInfo.arguments;
 testing=[args containsObject:@"--test"];
 if(testing){
  if(args.count!=3||![args[1] isEqual:@"--test"]||![args[2] length])exit(64);
  test=args[2];
 }
 NSBundle *bundle=NSBundle.mainBundle;
 permissionChange=updatePermissions(D,bundle.bundleIdentifier,
     [[bundle objectForInfoDictionaryKey:@"CFBundleVersion"] integerValue],testing,
     ^BOOL(NSArray *arguments){return runPrivacyTool(arguments);});
 [D registerDefaults:@{@"code":@49,@"mods":@(controlKey|optionKey),@"label":@"⌃⌥Space",@"focus":@YES,@"sound":@YES,@"live":@YES}];
 tray=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
 tray.menu=[NSMenu new];tray.menu.delegate=self;
 tray.menu.autoenablesItems=NO;
 on=tone(YES);off=tone(NO);
 EventTypeSpec events[]={{kEventClassKeyboard,kEventHotKeyPressed},{kEventClassKeyboard,kEventHotKeyReleased}};
 if(!testing&&InstallApplicationEventHandler(handle,2,events,NULL,NULL)==noErr)
 [self bind:[D integerForKey:@"code"] mods:[D integerForKey:@"mods"]];
 [self showRU:@"Загрузка модели…" en:@"Loading model…"];
 [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(sleep:) name:NSWorkspaceWillSleepNotification object:nil];
 if(!testing){
  [self checkUpdates:NO];
  [NSTimer scheduledTimerWithTimeInterval:86400 repeats:YES block:^(NSTimer *timer){[self checkUpdates:NO];}];
 }
 initialize([NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"models"].fileSystemRepresentation,report);
}
-(void)showRU:(NSString*)ru en:(NSString*)en {
 copied=NO;
 noteRU=ru;
 noteEN=en;
 [self refreshStatus];
}
-(BOOL)missingTypingAccess {
 return !testing&&(flag(@"live")||flag(@"paste"))&&!AXIsProcessTrusted();
}
-(void)requestTypingAccess {
 if(![self missingTypingAccess])return;
 AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES});
 // macOS prompts asynchronously. Refresh the tray as soon as the user grants access.
 [accessTimer invalidate];
 __block int ticks=120;
 accessTimer=[NSTimer scheduledTimerWithTimeInterval:1 repeats:YES block:^(NSTimer *timer){
  if(![self missingTypingAccess]||--ticks==0){
   [timer invalidate];
   self->accessTimer=nil;
   [self refreshStatus];
  }
 }];
}
-(void)explainPermissionChange {
 waiting=YES;
 NSAlert *alert=[NSAlert new];
 BOOL typing=flag(@"live")||flag(@"paste");
 if(permissionChange==PermissionsFailed){
  alert.messageText=UI(@"Проверьте разрешения PepeKey",@"Check PepeKey permissions");
  alert.informativeText=UI(@"macOS не удалось сбросить все разрешения. Проверьте микрофон и универсальный доступ. Если ввод не работает, удалите старую запись PepeKey кнопкой «−» и добавьте приложение заново.",
                           @"macOS could not reset both permissions. Check Microphone and Accessibility. If typing fails, remove the old PepeKey entry with the minus button and add the app again.");
 }else{
  alert.messageText=UI(@"PepeKey обновлён",@"PepeKey updated");
  alert.informativeText=typing?
   UI(@"Старые разрешения сброшены. Разрешите микрофон, затем включите PepeKey в «Универсальном доступе» для ввода текста. Настройки сохранены.",
      @"Previous permissions were reset. Allow microphone access, then enable PepeKey in Accessibility for typing. Your settings are saved."):
   UI(@"Старые разрешения сброшены. Разрешите микрофон для диктовки. В режиме копирования универсальный доступ не нужен.",
      @"Previous permissions were reset. Allow microphone access for dictation. Clipboard mode does not need Accessibility.");
 }
 [alert addButtonWithTitle:UI(@"Настроить доступ",@"Set up access")];
 [alert addButtonWithTitle:UI(@"Позже",@"Later")];
 [NSApp activateIgnoringOtherApps:YES];
 BOOL proceed=[alert runModal]==NSAlertFirstButtonReturn;
 waiting=NO;
 if(!proceed)return;
 AVAuthorizationStatus access=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
 if(access==AVAuthorizationStatusNotDetermined)[self requestMicrophone];
 else if(access!=AVAuthorizationStatusAuthorized||!typing)
  [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone"]];
 else if([self missingTypingAccess])[self requestTypingAccess];
 else [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];
}
-(NSString*)statusText {
 if(installing)return UI(@"Устанавливаю обновление…",@"Installing update…");
 NSString *status=UI(noteRU,noteEN);
 if(!testing&&ready&&!busy&&!mic&&!waiting){
  AVAuthorizationStatus access=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
  if(access==AVAuthorizationStatusDenied||access==AVAuthorizationStatusRestricted)
   status=UI(@"Нет доступа к микрофону",@"Microphone access denied");
  else if(access==AVAuthorizationStatusNotDetermined)
   status=UI(@"Разрешите микрофон",@"Allow microphone access");
  else if(!copied&&([noteEN isEqual:@"Ready"]||[noteEN isEqual:@"Press the shortcut again"])&&[self missingTypingAccess])
   status=UI(@"Разрешите ввод текста",@"Allow typing");

 }
 return status;
}
-(void)refreshStatus {
 AVAuthorizationStatus access=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
 BOOL blocked=access!=AVAuthorizationStatusAuthorized||[self missingTypingAccess];
 TrayPose pose=mic?TrayListen:failed||!key?TrayAlert:busy||!ready?TrayThink:blocked?TrayAlert:TrayRest;
 NSString *status=[self statusText];
 NSString *label=[@"PepeKey · " stringByAppendingString:status];
 tray.button.image=copied&&!mic?[NSImage imageWithSystemSymbolName:@"doc.on.clipboard" accessibilityDescription:label]:menuFrog(pose,label);
 tray.button.contentTintColor=mic?NSColor.systemRedColor:nil;
 tray.button.toolTip=[NSString stringWithFormat:@"PepeKey · %@ · %@",status,shortcutLabel()];
}
-(NSMenuItem*)row:(NSString*)title tag:(NSInteger)tag icon:(NSString*)icon {
 NSMenuItem *item=[tray.menu addItemWithTitle:title action:@selector(selectRow:) keyEquivalent:@""];
 item.target=self;
 item.tag=tag;
 item.enabled=!mic&&!busy&&!waiting&&!installing;
 if(icon)item.image=[NSImage imageWithSystemSymbolName:icon accessibilityDescription:nil];
 return item;
}
-(void)choices:(NSString*)title icon:(NSString*)icon tag:(NSInteger)tag
        labels:(NSArray<NSString*>*)labels tags:(NSArray<NSNumber*>*)tags selected:(NSInteger)selected {
 NSString *current=labels[[tags indexOfObject:@(selected)]];
 NSMenuItem *parent=[self row:[NSString stringWithFormat:@"%@ · %@",title,current] tag:tag icon:icon];
 parent.action=NULL;
 NSMenu *menu=[[NSMenu alloc] initWithTitle:title];
 menu.autoenablesItems=NO;
 for(NSUInteger idx=0;idx<labels.count;idx++){
  NSMenuItem *choice=[menu addItemWithTitle:labels[idx] action:@selector(selectRow:) keyEquivalent:@""];
  choice.tag=tags[idx].integerValue;
  choice.target=self;
  choice.state=choice.tag==selected;
  choice.enabled=parent.enabled;
 }
 parent.submenu=menu;
}
-(void)menuNeedsUpdate:(NSMenu*)m {
 [m removeAllItems];
 [self refreshStatus];
 [m addItem:[NSMenuItem sectionHeaderWithTitle:[@"PepeKey · " stringByAppendingString:[self statusText]]]];
 if(mic)[self row:UI(@"Остановить запись",@"Stop recording") tag:9 icon:@"stop.circle.fill"].enabled=YES;
 if([self missingTypingAccess])
  [self row:UI(@"Разрешить ввод…",@"Allow typing…") tag:12 icon:@"accessibility"];
 AVAuthorizationStatus access=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
 if(!testing&&access==AVAuthorizationStatusNotDetermined)
  [self row:UI(@"Разрешить микрофон…",@"Allow microphone…") tag:31 icon:@"mic"];
 if(access==AVAuthorizationStatusDenied||access==AVAuthorizationStatusRestricted)
  [self row:UI(@"Настройки микрофона…",@"Microphone settings…") tag:14 icon:@"mic.slash"];
 NSString *shortcut=key?UI(@"Изменить сочетание",@"Change shortcut"):UI(@"Сочетание занято",@"Shortcut unavailable");
 [self row:[NSString stringWithFormat:@"%@ · %@…",shortcut,shortcutLabel()] tag:5 icon:key?@"keyboard":@"exclamationmark.triangle"];
 [m addItem:NSMenuItem.separatorItem];
 NSArray *languages=@[@"Русский",@"English"];
 [self choices:UI(@"Диктовка",@"Dictation") icon:@"mic" tag:20 labels:languages tags:@[@1,@2] selected:flag(@"en")?2:1];
 [self choices:UI(@"Запись",@"Recording") icon:@"record.circle" tag:21
        labels:@[UI(@"Удерживать",@"Hold to talk"),UI(@"Переключатель",@"Toggle")]
          tags:@[@3,@4] selected:flag(@"toggle")?4:3];
 [self choices:UI(@"Ввод",@"Output") icon:@"text.cursor" tag:22
        labels:@[UI(@"Во время речи",@"As you speak"),UI(@"После записи",@"Paste after recording"),UI(@"Только копировать",@"Clipboard only")]
          tags:@[@8,@7,@18] selected:flag(@"live")?8:flag(@"paste")?7:18];
 [m addItem:NSMenuItem.separatorItem];
 [self row:UI(@"Фокус на голосе",@"Voice focus") tag:13 icon:nil].state=flag(@"focus");
 [self row:UI(@"Звуковые сигналы",@"Sound cues") tag:6 icon:nil].state=flag(@"sound");
 [self row:UI(@"Проверить звук",@"Test sound") tag:11 icon:@"speaker.wave.2"];
 [m addItem:NSMenuItem.separatorItem];
 [self choices:UI(@"Интерфейс",@"Interface") icon:@"globe" tag:15 labels:languages tags:@[@16,@17] selected:russianUI()?16:17];
 NSString *update=installing?UI(@"Устанавливаю…",@"Installing…"):checking?UI(@"Проверяю обновления…",@"Checking for updates…"):
  available>0?[NSString stringWithFormat:UI(@"Обновить до %d.%d.%d и перезапустить",@"Update to %d.%d.%d and restart"),available>>16,(available>>8)&255,available&255]:
  UI(@"Проверить обновления…",@"Check for updates…");
 [self row:update tag:30 icon:@"arrow.down.circle"].enabled=!checking&&!mic&&!busy&&!waiting;
 [self row:UI(@"Выйти",@"Quit") tag:10 icon:@"power"].enabled=!installing;
 NSString *version=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
 [m addItem:[NSMenuItem sectionHeaderWithTitle:[UI(@"Версия ",@"Version ") stringByAppendingString:version]]];
}
-(void)selectRow:(NSMenuItem*)i{
 switch(i.tag){
 case 30:[self checkUpdates:YES];break;
 case 16:case 17:{
 NSString *lang=i.tag==16?@"ru":@"en";
 if(testing)testLanguage=lang;else [D setObject:lang forKey:@"interfaceLanguage"];
 [self refreshStatus];break;}

 case 14:[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone"]];break;
 case 31:[self requestMicrophone];break;
 case 12:[self requestTypingAccess];[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];break;
 case 1:case 2:[D setBool:i.tag==2 forKey:@"en"];break;
 case 3:case 4:[D setBool:i.tag==4 forKey:@"toggle"];break;
 case 5:[self shortcut];break;
 case 13:[D setBool:!flag(@"focus") forKey:@"focus"];break;
 case 6:[D setBool:!flag(@"sound") forKey:@"sound"];break;
 case 11:{
 playTone(on);
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,450*NSEC_PER_MSEC),dispatch_get_main_queue(),^{playTone(self->off);});
 break;}
 case 8:case 7:case 18:{
 [D setBool:i.tag==8 forKey:@"live"];
 [D setBool:i.tag==7 forKey:@"paste"];
 if(i.tag!=18)[self requestTypingAccess];
 [self refreshStatus];
 break;}
 case 9:[self stop];break;
 case 10:[NSApp terminate:nil];break;
 }
}
-(void)shortcut {
 if(waiting||busy||mic)return;
 waiting=YES;
 NSAlert *alert=[NSAlert new];
 alert.messageText=UI(@"Сочетание для диктовки",@"Dictation shortcut");
 alert.informativeText=UI(@"Нажмите сочетание или выберите клавиши мышью. Повторный клик снимает выбор.",@"Press a shortcut or choose the keys below. Click a modifier again to deselect it.");
 NSButton *save=[alert addButtonWithTitle:UI(@"Сохранить",@"Save")];
 [alert addButtonWithTitle:UI(@"Отмена",@"Cancel")].keyEquivalent=@"\e";
 ShortcutPicker *picker=[[ShortcutPicker alloc]initWithSave:save];
 alert.accessoryView=picker;
 id monitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent *e){
  if(e.window!=alert.window||NSApp.modalWindow!=alert.window)return e;
  return [picker capture:e];
 }];
 [NSApp activateIgnoringOtherApps:YES];
 while([alert runModal]==NSAlertFirstButtonReturn){
  UInt32 c=picker.code,m=picker.mods;
  if(key&&c==[D integerForKey:@"code"]&&m==[D integerForKey:@"mods"])break;
  if(![self bind:c mods:m]){
   picker.hint.stringValue=UI(@"Не удалось назначить сочетание. Выберите другое.",@"Could not register this shortcut. Choose another one.");
   continue;
  }
  [D setInteger:c forKey:@"code"];[D setInteger:m forKey:@"mods"];[D setObject:picker.label forKey:@"label"];
  break;
 }
 [NSEvent removeMonitor:monitor];
 edge(false,false,false);
 waiting=NO;
 [self refreshStatus];
}
-(void)requestMicrophone {
 waiting=YES;
 [self showRU:@"Доступ к микрофону" en:@"Microphone access"];
 [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL ok){
  dispatch_async(dispatch_get_main_queue(),^{
   self->waiting=NO;
   if(ok){
    [self showRU:@"Нажмите сочетание ещё раз" en:@"Press the shortcut again"];
    [self requestTypingAccess];
   }else [self showRU:@"Готово" en:@"Ready"];
  });
 }];
}
-(void)press:(BOOL)down{
 if(test||installing)return;
 int action=edge(down,flag(@"toggle"),mic!=NULL);
 if(action<0){[self stop];return;}
 if(action!=1||!ready||busy||waiting)return;
 AVAuthorizationStatus status=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
 if(status==AVAuthorizationStatusNotDetermined){[self requestMicrophone];return;}
 if(status!=AVAuthorizationStatusAuthorized){[self showRU:@"Готово" en:@"Ready"];return;}
 target=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
 streaming=flag(@"live");
 live=nil;fields=nil;
 begin_session(flag(@"en"),flag(@"focus"));mic=microphone();
 if(!mic){busy=YES;failed=YES;end_session();[self showRU:@"Микрофон недоступен" en:@"Microphone unavailable"];return;}
 if(!indicator)indicator=[Listening new];[indicator start];
 if(flag(@"sound"))playTone(on);
 [self captureField];
 if(!live&&!fields)[self showRU:@"Запись · Итог в буфер" en:@"Recording · Copy to clipboard"];else [self showRU:@"Идёт запись" en:@"Recording"];
}
-(void)captureField {
 Live *initial=(streaming||flag(@"paste"))?[[Live alloc]initWithPID:target]:nil;
 fields=streaming?[[FieldSession alloc]initWithLive:initial]:nil;
 live=streaming?nil:initial;
}
-(void)freezeField {
 if(fields&&![fields followFocus])fields=nil;
}
-(void)sleep:(NSNotification*)n{[self stop];edge(false,false,false);}
-(void)stop{
 if(!mic)return;
 [indicator stop];close_microphone(mic);mic=NULL;busy=YES;
 end_session();[self freezeField];if(flag(@"sound"))playTone(off);[self showRU:@"Распознаю…" en:@"Transcribing…"];
}
-(void)applicationWillTerminate:(NSNotification*)n{[accessTimer invalidate];if(key)UnregisterEventHotKey(key);close_microphone(mic);}
-(void)result:(int)code text:(NSString*)s{
 if(code==3){
 if(!test&&streaming&&mic&&fields.current.appendOnly&&![fields deliverCommitted:s]){
 fields=nil;[self showRU:@"Ввод приостановлен · Итог в буфер" en:@"Typing paused · Copy to clipboard"];
 }
 return;
 }
 if(code==2){
 if(test){
 if(!drafts++)NSLog(@"First partial %@",s);
 NSUInteger prefix=commonPrefix(simulated,s);
 [simulated replaceCharactersInRange:NSMakeRange(prefix,simulated.length-prefix) withString:[s substringFromIndex:prefix]];
 if(![simulated isEqual:s])exit(5);
 }else if(streaming&&mic){
 if(fields&&![fields deliver:s final:NO]){fields=nil;[self showRU:@"Ввод приостановлен · Итог в буфер" en:@"Typing paused · Copy to clipboard"];}
 }
 return;
 }


 if(code<0){failed=YES;ready=NO;[self stop];[self showRU:@"Ошибка модели" en:@"Model error"];if(test){NSLog(@"%@",s);exit(1);}return;}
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
 [self showRU:@"Микрофон недоступен" en:@"Microphone unavailable"];
 [self menuNeedsUpdate:tray.menu];
 BOOL enBefore=flag(@"en");
 for(NSNumber *choice in @[@16,@17,@16]){
 NSMenuItem *item=[[[tray.menu itemWithTag:15] submenu] itemWithTag:choice.integerValue];
 if(!item||!item.enabled)exit(21);
 [self selectRow:item];[self menuNeedsUpdate:tray.menu];
 BOOL ru=choice.integerValue==16;
 if(![tray.menu.itemArray.firstObject.title isEqual:ru?@"PepeKey · Микрофон недоступен":@"PepeKey · Microphone unavailable"])exit(23);
 for(NSNumber *tag in @[@15,@20,@21,@22]){
  NSMenu *choices=[tray.menu itemWithTag:tag.integerValue].submenu;
  NSInteger checked=0;
  for(NSMenuItem *choice in choices.itemArray)checked+=choice.state==NSControlStateValueOn;
  if(checked!=1)exit(24);
 }
 if(![[tray.menu itemWithTag:10].title isEqual:ru?@"Выйти":@"Quit"]||
 ![tray.menu.itemArray.lastObject.title hasPrefix:ru?@"Версия ":@"Version "]||
 ![[[tray.menu itemWithTag:15].submenu itemWithTag:choice.integerValue] state]||flag(@"en")!=enBefore)exit(22);
 }
 NSLog(@"UI ru -> en -> ru OK; dictation unchanged");
 NSMenuItem *footer=tray.menu.itemArray.lastObject;
 NSLog(@"Footer: %@",footer.title);
 if(!footer.isSectionHeader||![footer.title hasPrefix:UI(@"Версия ", @"Version ")])exit(9);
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
 [self showRU:@"Готово" en:@"Ready"];
 if(permissionChange!=PermissionsUnchanged){[self explainPermissionChange];return;}
 if(!flag(@"welcome14")){
 [D setBool:YES forKey:@"welcome14"];
 waiting=YES;
 NSAlert *a=[NSAlert new];
 a.messageText=UI(@"PepeKey в строке меню",@"PepeKey is in your menu bar");
 NSString *hint=flag(@"toggle")
  ?UI(@"Нажмите %@, чтобы начать диктовку. Нажмите ещё раз, чтобы закончить.",@"Press %@ to dictate. Press again to stop.")
  :UI(@"Удерживайте %@ и говорите. Отпустите клавиши, чтобы закончить.",@"Hold %@ while speaking. Release to stop.");
 NSString *start=key?[NSString stringWithFormat:hint,shortcutLabel()]
  :UI(@"Сочетание занято. Выберите другое в меню PepeKey.",@"Shortcut unavailable. Choose another in the PepeKey menu.");
 BOOL needsAccess=(flag(@"live")||flag(@"paste"))&&!AXIsProcessTrusted();
 NSString *permissions=needsAccess
  ?UI(@"Для ввода в другие приложения разрешите PepeKey управлять Mac в разделе «Универсальный доступ».",@"Allow PepeKey in Accessibility to type into other apps.")
  :UI(@"Нажмите значок лягушки, чтобы изменить настройки.",@"Click the frog icon to change settings.");
 a.informativeText=[@[start,permissions,UI(@"При первом запросе разрешите микрофон и повторите сочетание.",@"When prompted, allow microphone access and use the shortcut again.")] componentsJoinedByString:@"\n\n"];
 if(needsAccess)[a addButtonWithTitle:UI(@"Настроить ввод",@"Set up typing")];
 [a addButtonWithTitle:UI(@"Закрыть",@"Close")];
 [NSApp activateIgnoringOtherApps:YES];
 if([a runModal]==NSAlertFirstButtonReturn&&needsAccess)[self requestTypingAccess];
 waiting=NO;
 }
 return;
 }
 if(failed){failed=NO;[self showRU:@"Микрофон недоступен" en:@"Microphone unavailable"];return;}
 Live *destination=live;
 live=nil;
 BOOL inserted=streaming&&[fields deliver:s final:YES];
 BOOL unverified=fields.needsCopy||fields.current.appendOnly;
 fields=nil;
 if(inserted&&s.length&&!unverified){[self showRU:@"Готово" en:@"Ready"];return;}
 if(!s.length){[self showRU:@"Речь не распознана" en:@"No speech detected"];return;}
 BOOL paste=!streaming&&flag(@"paste")&&[destination canPaste];
 if(paste)s=[destination spaced:s];
 NSPasteboard *p=NSPasteboard.generalPasteboard;
 NSInteger change=[p prepareForNewContentsWithOptions:NSPasteboardContentsCurrentHostOnly];
 if(![p setData:[NSData data] forType:@"org.nspasteboard.ConcealedType"]||
    ![p setString:s forType:NSPasteboardTypeString]||p.changeCount!=change){
  [self showRU:@"Не удалось скопировать" en:@"Couldn’t copy text"];
  return;
 }
 if(paste&&[destination canPaste]&&p.changeCount==change&&postKey(target,kVK_ANSI_V,kCGEventFlagMaskCommand,nil)){
  [self showRU:@"Готово" en:@"Ready"];
  return;
 }
 if(unverified&&inserted)[self showRU:@"Ввод с клавиатуры · Копия в буфере" en:@"Typed · Copied to clipboard"];
 else [self showRU:@"Скопировано в буфер" en:@"Copied to clipboard"];
 copied=YES;
 [self refreshStatus];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3*NSEC_PER_SEC),dispatch_get_main_queue(),^{
  if(self->copied){self->copied=NO;[self refreshStatus];}
 });
}
@end
int main(){@autoreleasepool{[NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];app=[Menu new];NSApp.delegate=app;[NSApp run];}return 0;}
