// Pick a physical key even if macOS consumes the keyboard event first.
static const UInt32 shortcutMasks[]={controlKey,optionKey,shiftKey,cmdKey};
static const NSEventModifierFlags shortcutFlags[]={NSEventModifierFlagControl,NSEventModifierFlagOption,NSEventModifierFlagShift,NSEventModifierFlagCommand};
static const UInt32 shortcutCodes[]={
 kVK_Space,kVK_ANSI_A,kVK_ANSI_B,kVK_ANSI_C,kVK_ANSI_D,kVK_ANSI_E,kVK_ANSI_F,
 kVK_ANSI_G,kVK_ANSI_H,kVK_ANSI_I,kVK_ANSI_J,kVK_ANSI_K,kVK_ANSI_L,kVK_ANSI_M,
 kVK_ANSI_N,kVK_ANSI_O,kVK_ANSI_P,kVK_ANSI_Q,kVK_ANSI_R,kVK_ANSI_S,kVK_ANSI_T,
 kVK_ANSI_U,kVK_ANSI_V,kVK_ANSI_W,kVK_ANSI_X,kVK_ANSI_Y,kVK_ANSI_Z,
 kVK_ANSI_0,kVK_ANSI_1,kVK_ANSI_2,kVK_ANSI_3,kVK_ANSI_4,kVK_ANSI_5,kVK_ANSI_6,kVK_ANSI_7,kVK_ANSI_8,kVK_ANSI_9,
 kVK_ANSI_LeftBracket,kVK_ANSI_RightBracket,kVK_ANSI_Semicolon,kVK_ANSI_Quote,kVK_ANSI_Comma,kVK_ANSI_Period,
 kVK_ANSI_Grave,kVK_ANSI_Backslash,kVK_ANSI_Slash,kVK_ANSI_Minus,kVK_ANSI_Equal,
 kVK_ANSI_Keypad0,kVK_ANSI_Keypad1,kVK_ANSI_Keypad2,kVK_ANSI_Keypad3,kVK_ANSI_Keypad4,
 kVK_ANSI_Keypad5,kVK_ANSI_Keypad6,kVK_ANSI_Keypad7,kVK_ANSI_Keypad8,kVK_ANSI_Keypad9,
 kVK_F1,kVK_F2,kVK_F3,kVK_F4,kVK_F5,kVK_F6,kVK_F7,kVK_F8,kVK_F9,kVK_F10,kVK_F11,kVK_F12
};

static NSString *layoutKey(const UCKeyboardLayout *layout,UInt32 code,NSString *fallback){
 if(!layout)return fallback;
 UInt32 state=0;
 UniChar chars[8];
 UniCharCount n=0;
 OSStatus err=UCKeyTranslate(layout,code,kUCKeyActionDisplay,0,LMGetKbdType(),
                             kUCKeyTranslateNoDeadKeysMask,&state,8,&n,chars);
 if(err||!n||chars[0]<32)return fallback;
 return [NSString stringWithCharacters:chars length:n].uppercaseString;
}

@interface ShortcutPicker:NSView
@property(strong) NSArray<NSButton*> *buttons;
@property(strong) NSPopUpButton *keys;
@property(strong) NSTextField *hint;
@property(weak) NSButton *save;
@end

@implementation ShortcutPicker
-(UInt32)mods {
 UInt32 m=0;
 for(int i=0;i<4;i++)if(_buttons[i].state==NSControlStateValueOn)m|=shortcutMasks[i];
 return m;
}
-(UInt32)code {return (UInt32)_keys.selectedTag;}
-(NSString*)label {
 NSMutableString *s=[NSMutableString new];
 for(NSButton *button in _buttons)if(button.state==NSControlStateValueOn)[s appendString:button.title];
 [s appendString:self.code==kVK_Space?@"Space":_keys.titleOfSelectedItem];
 return s;
}
-(void)update:(id)sender {
 UInt32 m=self.mods,c=self.code;
 BOOL functionKey=[_keys.titleOfSelectedItem hasPrefix:@"F"]&&_keys.titleOfSelectedItem.length>1;
 BOOL standard=m==cmdKey&&[@[@(kVK_ANSI_C),@(kVK_ANSI_V),@(kVK_ANSI_X),@(kVK_ANSI_Z),@(kVK_ANSI_A),@(kVK_ANSI_Q)] containsObject:@(c)];
 _save.enabled=!standard&&((m&~shiftKey)||functionKey);
 if(!_save.enabled)_hint.stringValue=standard?UI(@"Команда macOS. Добавьте ⌥ или ⌃.",@"Standard shortcut. Add ⌥ or ⌃."):UI(@"Добавьте ⌃, ⌥ или ⌘.",@"Add ⌃, ⌥ or ⌘.");
 else if(systemShortcut(c,m))_hint.stringValue=UI(@"Сочетание также используется macOS. Можно сохранить и проверить.",@"macOS uses this shortcut too. You can save it and try it.");
 else _hint.stringValue=@"";
}
-(void)selectCode:(UInt32)c mods:(UInt32)m {
 if(![_keys selectItemWithTag:c])return;
 for(int i=0;i<4;i++)_buttons[i].state=(m&shortcutMasks[i])?NSControlStateValueOn:NSControlStateValueOff;
 [self update:nil];
}
-(instancetype)initWithSave:(NSButton*)save {
 self=[super initWithFrame:NSMakeRect(0,0,320,78)];
 if(!self)return nil;
 _save=save;
 NSMutableArray *buttons=[NSMutableArray array];
 NSArray *names=@[@"Control",@"Option",@"Shift",@"Command"];
 NSArray *symbols=@[@"⌃",@"⌥",@"⇧",@"⌘"];
 for(int i=0;i<4;i++){
  NSButton *button=[NSButton buttonWithTitle:symbols[i] target:self action:@selector(update:)];
  button.buttonType=NSButtonTypePushOnPushOff;
  button.bezelStyle=NSBezelStyleRounded;
  button.font=[NSFont systemFontOfSize:17];
  button.frame=NSMakeRect(i*49,42,49,32);
  button.toolTip=names[i];[button setAccessibilityLabel:names[i]];
  [self addSubview:button];[buttons addObject:button];
 }
 _buttons=buttons;
 _keys=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(200,43,120,30) pullsDown:NO];
 [_keys setAccessibilityLabel:UI(@"Клавиша",@"Key")];
 NSString *letters=@"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789[];',.`\\/-=";
 TISInputSourceRef source=TISCopyCurrentKeyboardLayoutInputSource();
 CFDataRef data=source?TISGetInputSourceProperty(source,kTISPropertyUnicodeKeyLayoutData):NULL;
 const UCKeyboardLayout *layout=data?(const UCKeyboardLayout*)CFDataGetBytePtr(data):NULL;
 for(NSUInteger i=0;i<sizeof(shortcutCodes)/sizeof(shortcutCodes[0]);i++){
  NSString *title;
  if(!i)title=UI(@"Пробел",@"Space");
  else if(i<=letters.length)title=layoutKey(layout,shortcutCodes[i],[letters substringWithRange:NSMakeRange(i-1,1)]);
  else if(i<=letters.length+10)title=[NSString stringWithFormat:@"Num %lu",(unsigned long)(i-letters.length-1)];
  else title=[NSString stringWithFormat:@"F%lu",(unsigned long)(i-letters.length-10)];
  if([_keys itemWithTitle:title])title=[NSString stringWithFormat:@"%@ (%u)",title,shortcutCodes[i]];
  [_keys addItemWithTitle:title];_keys.lastItem.tag=shortcutCodes[i];
 }
 if(source)CFRelease(source);
 _keys.target=self;_keys.action=@selector(update:);[self addSubview:_keys];
 _hint=[NSTextField wrappingLabelWithString:@""];
 _hint.frame=NSMakeRect(4,0,312,38);_hint.textColor=NSColor.secondaryLabelColor;
 _hint.font=[NSFont systemFontOfSize:NSFont.smallSystemFontSize];[self addSubview:_hint];
 UInt32 code=[D integerForKey:@"code"];
 if(![_keys.menu itemWithTag:code]){
  NSString *base=[[D stringForKey:@"label"] stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"⌃⌥⇧⌘"]];
  [_keys addItemWithTitle:base];_keys.lastItem.tag=code;
 }
 [self selectCode:code mods:[D integerForKey:@"mods"]];
 return self;
}
-(NSEvent*)capture:(NSEvent*)e {
 if(e.keyCode==kVK_Escape||e.keyCode==kVK_Return||e.keyCode==kVK_Tab)return e;
 if(![_keys.menu itemWithTag:e.keyCode]){
  NSString *s=e.charactersIgnoringModifiers.uppercaseString;
  if(!s.length||[s rangeOfCharacterFromSet:NSCharacterSet.alphanumericCharacterSet].location==NSNotFound)return e;
  if([_keys itemWithTitle:s])s=[NSString stringWithFormat:@"%@ (%u)",s,e.keyCode];
  [_keys addItemWithTitle:s];_keys.lastItem.tag=e.keyCode;
 }
 UInt32 m=0;
 for(int i=0;i<4;i++)if(e.modifierFlags&shortcutFlags[i])m|=shortcutMasks[i];
 if(!m&&e.keyCode==kVK_Space)return e;
 [self selectCode:e.keyCode mods:m];
 return nil;
}
@end
