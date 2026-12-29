#pragma once
#import <Foundation/Foundation.h>

// Only the installed app can claim an upgrade. Never reset a whole service,
// even if a test host, CLI or damaged bundle has no identifier.
static NSString *const permissionBundle = @"agency.viamind.local.tinyasr.menu";
typedef NS_ENUM(NSInteger, PermissionChange) {
    PermissionsUnchanged, PermissionsReset, PermissionsFailed
};

static inline BOOL runPrivacyTool(NSArray<NSString *> *arguments) {
    NSTask *task = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/tccutil"];
    task.arguments = arguments;
    task.standardOutput = NSFileHandle.fileHandleWithNullDevice;
    if (![task launchAndReturnError:nil]) return NO;
    [task waitUntilExit];
    return task.terminationReason == NSTaskTerminationReasonExit && task.terminationStatus == 0;
}

static PermissionChange updatePermissions(NSUserDefaults *defaults, NSString *identifier,
                                          NSInteger build, BOOL testing,
                                          BOOL (^reset)(NSArray<NSString *> *)) {
    if (testing || build <= 0 || ![permissionBundle isEqualToString:identifier])
        return PermissionsUnchanged;
    NSInteger previous = [defaults integerForKey:@"permissionsBuild"];
    if (build <= previous) return PermissionsUnchanged;
    // 1.5.6 and earlier stored the first-run flag, but no build number.
    BOOL upgrading = previous > 0 || [defaults boolForKey:@"welcome14"];
    [defaults setInteger:build forKey:@"permissionsBuild"];
    if (!upgrading) return PermissionsUnchanged;

    // Run before either API is first queried. A failed reset must not cause
    // an ordinary relaunch to revoke an access the user has just granted.
    BOOL ok = YES;
    for (NSString *service in @[@"Accessibility", @"Microphone"]) {
        if (!reset(@[@"reset", service, permissionBundle])) ok = NO;
    }
    return ok ? PermissionsReset : PermissionsFailed;
}
