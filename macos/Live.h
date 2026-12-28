#import "../FieldBoundary.h"
// Access only the focused field and the range written during this session.
static id attr(AXUIElementRef element,CFStringRef name){
 CFTypeRef value=NULL;
 if(!element||AXUIElementCopyAttributeValue(element,name,&value))return nil;
 return CFBridgingRelease(value);
}
static id focused(pid_t pid){
 if(pid<=0||pid==getpid()||NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier!=pid)return nil;
 AXUIElementRef a=AXUIElementCreateApplication(pid);
 AXUIElementSetMessagingTimeout(a,0.12);
 id f=attr(a,kAXFocusedUIElementAttribute);CFRelease(a);return f;
}
static id rangeValue(NSUInteger pos,NSUInteger len){
 CFRange r=CFRangeMake(pos,len);
 return CFBridgingRelease(AXValueCreate(kAXValueCFRangeType,&r));
}
static NSInteger caret(AXUIElementRef field){
 id v=attr(field,kAXSelectedTextRangeAttribute);CFRange r;
 if(!v||CFGetTypeID((__bridge CFTypeRef)v)!=AXValueGetTypeID()||
 !AXValueGetValue((__bridge AXValueRef)v,kAXValueCFRangeType,&r)||r.length)return -1;
 return r.location;
}
static BOOL selectedRange(AXUIElementRef f,NSInteger start,NSUInteger length){
 id v=attr(f,kAXSelectedTextRangeAttribute);CFRange r;
 return v&&CFGetTypeID((__bridge CFTypeRef)v)==AXValueGetTypeID()&&AXValueGetValue((__bridge AXValueRef)v,kAXValueCFRangeType,&r)&&r.location==start&&r.length>=0&&(NSUInteger)r.length==length;
}
static NSUInteger commonPrefix(NSString *a,NSString *b){
 NSUInteger i=0;
 while(i<a.length&&i<b.length&&[a characterAtIndex:i]==[b characterAtIndex:i])i++;
 if(i&&CFStringIsSurrogateHighCharacter([a characterAtIndex:i-1]))i--;
 return i;
}
// Keyboard events must never send Return into chat apps. Keep paragraph
// boundaries equivalent to a single word separator when comparing drafts.
static NSString *keyboardText(NSString *text){
 if([text rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location==NSNotFound)return text;
 NSArray *words=[text componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
 NSMutableArray *parts=[NSMutableArray array];
 for(NSString *word in words){
  for(NSString *part in [word componentsSeparatedByCharactersInSet:NSCharacterSet.controlCharacterSet])
   if(part.length)[parts addObject:part];
 }
 NSString *flat=[parts componentsJoinedByString:@" "];
 return flat.length&&[text hasPrefix:@" "]?[@" " stringByAppendingString:flat]:flat;
}
@interface Live:NSObject
@property(strong) id field;
@property(copy) NSString *previous;
@property NSInteger anchor;
@property pid_t pid;
@property BOOL keyboard,needsSpace;
@property BOOL selectable,appendOnly;
@property(strong) id window;
@property(copy) NSString *draft;
@end
static NSString *slice(AXUIElementRef f,NSInteger pos,NSUInteger length){
 if(!length)return @"";
 CFTypeRef old=NULL;
 if(!AXUIElementCopyParameterizedAttributeValue(f,kAXStringForRangeParameterizedAttribute,
 (__bridge CFTypeRef)rangeValue(pos,length),&old)&&old)return CFBridgingRelease(old);
 NSNumber *count=attr(f,kAXNumberOfCharactersAttribute);
 if(count&&count.integerValue>65536)return nil;
 NSString *value=attr(f,kAXValueAttribute);
 if(![value isKindOfClass:NSString.class]||value.length<pos+length)return nil;
 return [value substringWithRange:NSMakeRange(pos,length)];
}
static BOOL postKey(pid_t pid,CGKeyCode code,CGEventFlags flags,NSString *text){
 UniChar chars[20];
 if(text.length>20)return NO;
 if(text.length)[text getCharacters:chars range:NSMakeRange(0,text.length)];
 for(int down=1;down>=0;down--){
 CGEventRef event=CGEventCreateKeyboardEvent(NULL,code,down);
 if(!event)return NO;
 CGEventSetFlags(event,flags);
 if(text.length)CGEventKeyboardSetUnicodeString(event,text.length,chars);
 CGEventPostToPid(pid,event);CFRelease(event);
 }
 return YES;
}
@implementation Live
-(instancetype)initWithPID:(pid_t)pid{
 return [self initWithPID:pid returningTo:nil];
}
-(instancetype)initWithPID:(pid_t)pid returningTo:(NSMapTable*)visited{
 if(!(self=[super init])||!AXIsProcessTrusted())return nil;
 if(IsSecureEventInputEnabled()||pid<=0||pid==getpid())return nil;
 NSString *bundle=[NSRunningApplication runningApplicationWithProcessIdentifier:pid].bundleIdentifier;
 NSString *path=[NSRunningApplication runningApplicationWithProcessIdentifier:pid].bundleURL.path;
 BOOL electron=[NSFileManager.defaultManager fileExistsAtPath:[path stringByAppendingPathComponent:@"Contents/Frameworks/Electron Framework.framework"]];
 AXUIElementRef owner=AXUIElementCreateApplication(pid);
 AXUIElementSetMessagingTimeout(owner,0.2);
 // Request the editor's accessibility tree in Chromium-based desktops.
 Boolean manual=false;
 AXUIElementIsAttributeSettable(owner,CFSTR("AXManualAccessibility"),&manual);
 if((manual||electron||[bundle isEqual:@"com.openai.codex"]||[bundle isEqual:@"com.hnc.Discord"])&&
 ![attr(owner,CFSTR("AXManualAccessibility")) boolValue])
 AXUIElementSetAttributeValue(owner,CFSTR("AXManualAccessibility"),kCFBooleanTrue);
 CFRelease(owner);
 _field=focused(pid);_pid=pid;_previous=@"";
 AXUIElementRef f=(__bridge AXUIElementRef)_field;
 if(!f)return nil;
 AXUIElementSetMessagingTimeout(f,0.12);
 if([attr(f,kAXSubroleAttribute) isEqual:(__bridge NSString*)kAXSecureTextFieldSubrole])return nil;
 Boolean writable=false,selectable=false;
 AXUIElementIsAttributeSettable(f,kAXSelectedTextAttribute,&writable);
 AXUIElementIsAttributeSettable(f,kAXSelectedTextRangeAttribute,&selectable);
 _selectable=selectable;_keyboard=!writable;
 NSString *role=attr(f,kAXRoleAttribute);
 if(!writable&&![@[@"AXTextField",@"AXTextArea",@"AXComboBox",@"AXSearchField"] containsObject:role]&&![attr(f,CFSTR("AXEditable")) boolValue])return nil;
 _window=attr(f,kAXWindowAttribute);
 _anchor=caret(f);
 // Tab can select an entire field. Collapse only a selection which is
 // exactly the text we inserted here earlier during this recording.
 if(_anchor<0&&visited&&selectable){
  NSString *own=[visited objectForKey:_field];
  if(own.length&&selectedRange(f,0,own.length)&&[own isEqual:slice(f,0,own.length)]&&
     [self stillFocused]&&[own isEqual:attr(f,kAXValueAttribute)]){
   AXUIElementSetAttributeValue(f,kAXSelectedTextRangeAttribute,(__bridge CFTypeRef)rangeValue(own.length,0));
   _anchor=caret(f);
   if(_anchor!=(NSInteger)own.length)return nil;
  }
 }
 if(_anchor>0){
  NSString *left=slice(f,_anchor-1,1);
  _needsSpace=left.length&&([NSCharacterSet.alphanumericCharacterSet characterIsMember:[left characterAtIndex:0]]||
    [@".,;:!?…)]}»" containsString:left]);
 }
 if(_anchor<0){
 if(attr(f,kAXSelectedTextRangeAttribute)||[attr(f,kAXSelectedTextAttribute) length])return nil;
 _appendOnly=YES;
 }
 // Custom editors may advertise an AX setter that does not generate input events.
 if(electron||manual||[bundle isEqual:@"com.openai.codex"]||[bundle isEqual:@"com.tdesktop.Telegram"]||[bundle isEqual:@"com.hnc.Discord"])_keyboard=YES;
 return self;
}
-(BOOL)stillFocused{
 if(IsSecureEventInputEnabled()||![_field isEqual:focused(_pid)])return NO;
 AXUIElementRef f=(__bridge AXUIElementRef)_field;
 if([attr(f,kAXSubroleAttribute) isEqual:(__bridge NSString*)kAXSecureTextFieldSubrole])return NO;
 if(_window&& ![_window isEqual:attr(f,kAXWindowAttribute)])return NO;
 return YES;
}
// Never paste into a new field or replace a selection made during dictation.
-(BOOL)canPaste {
 return AXIsProcessTrusted() && !_appendOnly && _anchor>=0 && [self stillFocused]
     && caret((__bridge AXUIElementRef)_field)==_anchor;
}
-(BOOL)typeString:(NSString*)text{
 if(![self stillFocused])return NO;
 for(NSUInteger i=0;i<text.length;){
 NSRange r=[text rangeOfComposedCharacterSequenceAtIndex:i];
 if(i%12==0&&![self stillFocused])return NO;
 NSString *c=[text substringWithRange:r];
 if([c rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound)c=@" ";
 if(!postKey(_pid,0,0,c))return NO;
 i=NSMaxRange(r);
 }
 return YES;
}
// Some editors expose a focused field but no readable cursor. Never backspace
// there. Only append complete words shared by two successive hypotheses.
-(BOOL)appendDraft:(NSString*)text final:(BOOL)final{
 if(![self stillFocused])return NO;
 NSString *next=text;
 if(!final){
 NSUInteger n=commonPrefix(_draft?:@"",text);
 _draft=text;
 NSRange cut=[[text substringToIndex:n] rangeOfCharacterFromSet:NSCharacterSet.whitespaceAndNewlineCharacterSet options:NSBackwardsSearch];
 if(cut.location==NSNotFound||cut.location<=_previous.length)return YES;
 next=[text substringToIndex:cut.location];
 }
 if(_previous.length&&![next hasPrefix:_previous])return !final;
 if(![self typeString:[next substringFromIndex:_previous.length]])return NO;
 _previous=next;return YES;
}
-(NSString*)spaced:(NSString*)text {
 if(_needsSpace&&text.length&&[NSCharacterSet.alphanumericCharacterSet characterIsMember:[text characterAtIndex:0]])
  return [@" " stringByAppendingString:text];
 return text;
}
-(BOOL)deliver:(NSString*)text final:(BOOL)final{
 text=[self spaced:text];
 if(_keyboard||_appendOnly)text=keyboardText(text);
 if(![self stillFocused])return NO;
 if(_appendOnly)return [self appendDraft:text final:final];
 return [self update:text];
}
-(BOOL)matches:(NSString*)text{
 AXUIElementRef f=(__bridge AXUIElementRef)_field;
 return [self stillFocused]&&caret(f)==_anchor+(NSInteger)text.length&&
 [text isEqualToString:slice(f,_anchor,text.length)];
}
-(BOOL)update:(NSString*)next{
 if(_keyboard)next=keyboardText(next);
 AXUIElementRef f=(__bridge AXUIElementRef)_field;
 if(![self matches:_previous])return NO;
 NSUInteger prefix=commonPrefix(_previous,next);
 if(prefix==next.length&&prefix==_previous.length)return YES;
 NSString *oldTail=[_previous substringFromIndex:prefix];
 NSString *newTail=[next substringFromIndex:prefix];
 BOOL complete=NO;
 @try{
 if(oldTail.length){
 id range=rangeValue(_anchor+prefix,oldTail.length);
 if(!_selectable||AXUIElementSetAttributeValue(f,kAXSelectedTextRangeAttribute,(__bridge CFTypeRef)range)){
 if(![self matches:_previous]||oldTail.length>256)return NO;
 for(NSUInteger i=oldTail.length;i>0;){
 i=[oldTail rangeOfComposedCharacterSequenceAtIndex:i-1].location;
 if(!postKey(_pid,kVK_LeftArrow,kCGEventFlagMaskShift,nil))return NO;
 }
 }
 BOOL ok=NO;
 for(int k=0;k<8;k++){
 if(![_field isEqual:focused(_pid)])return NO;
 if(selectedRange(f,_anchor+prefix,oldTail.length)&&[oldTail isEqual:attr(f,kAXSelectedTextAttribute)]){ok=YES;break;}
 usleep(4000);
 }
 if(!ok){
 if([self stillFocused]&&selectedRange(f,_anchor+prefix,oldTail.length)&&[oldTail isEqual:slice(f,_anchor+prefix,oldTail.length)])ok=YES;
 if(!ok)return NO;
 }
 }
 if(![_field isEqual:focused(_pid)])return NO;
 if(!_keyboard){
 AXError result=AXUIElementSetAttributeValue(f,kAXSelectedTextAttribute,(__bridge CFTypeRef)newTail);
 if(!result){
 if([self matches:next]){_previous=next;complete=YES;return YES;}
 if(_selectable&&[_field isEqual:focused(_pid)]&&
 selectedRange(f,_anchor+prefix,newTail.length)&&
 [newTail isEqual:attr(f,kAXSelectedTextAttribute)]){
 AXUIElementSetAttributeValue(f,kAXSelectedTextRangeAttribute,(__bridge CFTypeRef)rangeValue(_anchor+next.length,0));
 }
 }else if(result==kAXErrorFailure&&!oldTail.length&&[self matches:_previous]){
 _keyboard=YES;
 }else if(result==kAXErrorAttributeUnsupported||result==kAXErrorNotImplemented||result==kAXErrorIllegalArgument){
 _keyboard=YES;
 }else return NO;
 }
 if(_keyboard){
 NSString *flat=keyboardText(next);
 if(prefix&&(flat.length<prefix||![flat hasPrefix:[next substringToIndex:prefix]]))return NO;
 next=flat;
 newTail=[next substringFromIndex:prefix];
 if(!oldTail.length&&![self matches:_previous])return NO;
 if(!newTail.length&&!postKey(_pid,kVK_Delete,0,nil))return NO;
 if(![self typeString:newTail])return NO;
 }
 for(int k=0;k<20;k++){
 if([self matches:next]){_previous=next;complete=YES;return YES;}
 usleep(5000);
 }
 // A no-op setter is common in custom web editors. Retry only when
 // position and content are both unchanged and no selection was made.
 if(!_keyboard&&!oldTail.length&&[self matches:_previous]){
 _keyboard=YES;return [self update:next];
 }
 if(_keyboard&&[self stillFocused]&&caret(f)==_anchor+(NSInteger)next.length&&!slice(f,_anchor,next.length)){
 _previous=next;complete=YES;_appendOnly=YES;return YES;
 }
 return NO;
 }@finally{
 if(!complete&&oldTail.length&&[self stillFocused]&&selectedRange(f,_anchor+prefix,oldTail.length)&&[oldTail isEqual:slice(f,_anchor+prefix,oldTail.length)]){
 AXUIElementSetAttributeValue(f,kAXSelectedTextRangeAttribute,(__bridge CFTypeRef)rangeValue(_anchor+_previous.length,0));
 }
 }
}
@end
static AVAudioPlayer *tone(BOOL rising){
 // Short rising / falling chirps, 16-bit mono PCM. Use the normal audio output.
 const int n=7680;
 NSMutableData *wave=[NSMutableData dataWithLength:44+n*2];
 uint32_t header[]={0x46464952,36+n*2,0x45564157,0x20746d66,16,0x00010001,48000,96000,0x00100002,0x61746164,n*2};
 memcpy(wave.mutableBytes,header,44);
 int16_t *p=(int16_t*)wave.mutableBytes+22;
 double phase=0;
 for(int i=0;i<n;i++){
 double t=(double)i/n;
 phase+=2*M_PI*(rising?570+350*t:840-350*t)/48000;
 p[i]=17500*sin(phase)*fmin(1,t*16)*pow(1-t,1.3);
 }
 AVAudioPlayer *player=[[AVAudioPlayer alloc]initWithData:wave error:nil];
 player.volume=0.85;return player;
}
static BOOL playTone(AVAudioPlayer *p){
 p.currentTime=0;
 if([p play])return YES;
 NSBeep();return NO;
}
