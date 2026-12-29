// Isolated defaults and a command recorder. Never modify real permissions.
#import "Permissions.h"
#include <assert.h>

int main(void) { @autoreleasepool {
    NSString *suite = [@"test.pepekey." stringByAppendingString:NSUUID.UUID.UUIDString];
    NSUserDefaults *d = [[NSUserDefaults alloc] initWithSuiteName:suite];
    NSMutableArray *calls = [NSMutableArray array];
    __block BOOL fail = NO;
    BOOL (^record)(NSArray *) = ^BOOL(NSArray *args) {
        [calls addObject:args];
        return !(fail && [args[1] isEqual:@"Accessibility"]);
    };
    @try {
        [d setBool:YES forKey:@"welcome14"];
        [d setInteger:42 forKey:@"code"];
        [d setBool:YES forKey:@"live"];
        assert(updatePermissions(d,nil,16,NO,record)==PermissionsUnchanged);
        assert(updatePermissions(d,@"other.app",16,NO,record)==PermissionsUnchanged);
        assert(updatePermissions(d,permissionBundle,16,YES,record)==PermissionsUnchanged);
        assert(updatePermissions(d,permissionBundle,0,NO,record)==PermissionsUnchanged);
        assert(!calls.count && ![d integerForKey:@"permissionsBuild"]);
        assert(updatePermissions(d,permissionBundle,16,NO,record)==PermissionsReset);
        NSArray *expected = @[@[@"reset",@"Accessibility",permissionBundle],
                              @[@"reset",@"Microphone",permissionBundle]];
        assert([calls isEqual:expected]);
        [calls removeAllObjects];
        assert(updatePermissions(d,permissionBundle,16,NO,record)==PermissionsUnchanged);
        assert(updatePermissions(d,permissionBundle,15,NO,record)==PermissionsUnchanged);
        assert(!calls.count);
        [d setBool:NO forKey:@"live"];
        fail = YES;
        assert(updatePermissions(d,permissionBundle,17,NO,record)==PermissionsFailed);
        assert(updatePermissions(d,permissionBundle,17,NO,record)==PermissionsUnchanged);
        assert([calls isEqual:expected] && [d integerForKey:@"code"]==42 && ![d boolForKey:@"live"]);
        [d removePersistentDomainForName:suite];
        [calls removeAllObjects];
        fail = NO;
        assert(updatePermissions(d,permissionBundle,16,NO,record)==PermissionsUnchanged);
        assert(!calls.count);
        assert(updatePermissions(d,permissionBundle,19,NO,record)==PermissionsReset);
        assert([calls isEqual:expected]);
        puts("Fresh install, migration, both per-app resets, relaunch, downgrade, failed command and skipped builds OK");
    } @finally {
        [d removePersistentDomainForName:suite];
    }
    return 0;
}}
