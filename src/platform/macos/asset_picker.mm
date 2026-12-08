#include "gex/platform/asset_setup.h"

#import <AppKit/AppKit.h>

namespace gex {

namespace {

void ensure_app_active() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
}

} // namespace

bool platform_show_asset_prompt(const char *title, const char *message) {
    @autoreleasepool {
        ensure_app_active();
        NSAlert *alert = [[[NSAlert alloc] init] autorelease];
        alert.alertStyle = NSAlertStyleInformational;
        alert.messageText = title ? [NSString stringWithUTF8String:title] : @"Gex";
        alert.informativeText = message ? [NSString stringWithUTF8String:message] : @"";
        [alert addButtonWithTitle:@"OK"];
        [alert addButtonWithTitle:@"Cancel"];
        const NSModalResponse response = [alert runModal];
        return response == NSAlertFirstButtonReturn;
    }
}

void platform_show_asset_error(const char *title, const char *message) {
    @autoreleasepool {
        ensure_app_active();
        NSAlert *alert = [[[NSAlert alloc] init] autorelease];
        alert.alertStyle = NSAlertStyleWarning;
        alert.messageText = title ? [NSString stringWithUTF8String:title] : @"Gex";
        alert.informativeText = message ? [NSString stringWithUTF8String:message] : @"";
        [alert addButtonWithTitle:@"OK"];
        [alert runModal];
    }
}

AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path) {
    return platform_pick_asset_folder(title, out_path) ? AssetPickStatus::Selected : AssetPickStatus::Cancelled;
}

bool platform_pick_asset_folder(const char *title, std::filesystem::path &out_path) {
    @autoreleasepool {
        ensure_app_active();
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseFiles = NO;
        panel.canChooseDirectories = YES;
        panel.allowsMultipleSelection = NO;
        panel.canCreateDirectories = NO;
        if (title) {
            panel.message = [NSString stringWithUTF8String:title];
        }
        const NSModalResponse response = [panel runModal];
        if (response != NSModalResponseOK)
            return false;
        NSURL *url = panel.URL;
        if (!url || !url.path)
            return false;
        const char *utf8 = url.path.UTF8String;
        if (!utf8 || !*utf8)
            return false;
        out_path = std::filesystem::path(utf8);
        return true;
    }
}

} // namespace gex
