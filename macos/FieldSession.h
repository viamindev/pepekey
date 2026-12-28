#import "../FieldBoundary.h"
// A field owns only the words it received during its current turn.
// Never edit an inactive field or follow a focus change after recording stops.
@interface FieldSession : NSObject
@property(strong) Live *current;
@property(strong) NSMapTable *visited;
@property(copy) NSString *lastDraft;
@property(copy) NSString *boundary;
@property BOOL needsCopy;
@end

@implementation FieldSession
-(instancetype)initWithLive:(Live*)initial {
 if(!initial||!(self=[super init]))return nil;
 _current=initial;
 _visited=[NSMapTable strongToStrongObjectsMapTable];
 _lastDraft=@"";
 return self;
}
-(BOOL)followFocus {
 Live *old=_current;
 if(!old||IsSecureEventInputEnabled())return NO;
 id next=focused(old.pid);
 if(!next)return NO;
 if([old.field isEqual:next])return [old stillFocused];
 if(!old.window||![old.window isEqual:attr((__bridge AXUIElementRef)next,kAXWindowAttribute)])return NO;
 if(old.anchor==0&&old.previous.length)[_visited setObject:old.previous forKey:old.field];
 else [_visited removeObjectForKey:old.field];
 Live *candidate=[[Live alloc]initWithPID:old.pid returningTo:_visited];
 if(!candidate||![candidate.field isEqual:next]||![candidate.window isEqual:old.window]||
    ![candidate stillFocused])return NO;
 _needsCopy|=old.appendOnly;
 _boundary=_lastDraft;
 _current=candidate;
 return YES;
}
-(NSString*)segment:(NSString*)text {
 if(!_boundary.length)return text;
 NSUInteger n=_boundary.length,len=text.length;
 NSMutableData *data=[NSMutableData dataWithLength:(n+len)*sizeof(unichar)];
 unichar *chars=data.mutableBytes;
 [_boundary getCharacters:chars range:NSMakeRange(0,n)];
 [text getCharacters:chars+n range:NSMakeRange(0,len)];
 size_t offset=fieldOffset(chars,n,chars+n,len);
 return offset==SIZE_MAX?nil:[text substringFromIndex:offset];
}
// An append-only editor cannot take provisional words back. A commit
// can lag behind the last preview, including a previous field's boundary.
-(BOOL)deliverCommitted:(NSString*)text {
 if(![self followFocus])return NO;
 if(!_current.appendOnly)return YES;
 NSString *part=[self segment:text];
 if(!part.length)return YES;
 return [_current deliver:part final:YES];
}
-(BOOL)deliver:(NSString*)text final:(BOOL)final {
 if(!final&&![self followFocus])return NO;
 NSString *part=[self segment:text];
 if(!part)return !final;
 if(![_current deliver:part final:final])return NO;
 _lastDraft=text;
 return YES;
}
@end
