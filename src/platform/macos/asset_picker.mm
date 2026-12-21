#include "gex/platform/asset_setup.h"
#include "../sdl2/app_icon_data.h"

#import <AppKit/AppKit.h>

#include <cstring>
#include <vector>

@interface GexSetupQuitHandler : NSObject <NSApplicationDelegate>
@property(nonatomic, assign) BOOL quitRequested;
@property(nonatomic, assign) NSOpenPanel *activePanel;
- (void)handleQuitEvent:(NSAppleEventDescriptor *)event withReplyEvent:(NSAppleEventDescriptor *)replyEvent;
@end

@implementation GexSetupQuitHandler

- (void)requestQuit {
    self.quitRequested = YES;
    if (self.activePanel) {
        [self.activePanel cancel:nil];
    }
    [NSApp abortModal];
}

- (void)handleQuitEvent:(NSAppleEventDescriptor *)event withReplyEvent:(NSAppleEventDescriptor *)replyEvent {
    (void)event;
    (void)replyEvent;
    [self requestQuit];
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    (void)sender;
    [self requestQuit];
    return NSTerminateCancel;
}

@end

namespace gex {

namespace {

bool g_quit_requested = false;

class ScopedModalQuitHandler {
  public:
    explicit ScopedModalQuitHandler(NSOpenPanel *panel = nil)
        : handler_([[GexSetupQuitHandler alloc] init]), prev_delegate_([NSApp delegate]) {
        handler_.activePanel = panel;
        [NSApp setDelegate:handler_];
        [[NSAppleEventManager sharedAppleEventManager] setEventHandler:handler_
                                                           andSelector:@selector(handleQuitEvent:withReplyEvent:)
                                                         forEventClass:kCoreEventClass
                                                            andEventID:kAEQuitApplication];
    }

    ~ScopedModalQuitHandler() {
        if (handler_.quitRequested)
            g_quit_requested = true;
        [[NSAppleEventManager sharedAppleEventManager] removeEventHandlerForEventClass:kCoreEventClass
                                                                            andEventID:kAEQuitApplication];
        if ([NSApp delegate] == handler_)
            [NSApp setDelegate:prev_delegate_];
        [handler_ release];
    }

    bool quit_requested() const {
        return handler_.quitRequested == YES;
    }

  private:
    GexSetupQuitHandler *handler_;
    id<NSApplicationDelegate> prev_delegate_;
};

NSImage *load_app_icon() {
    NSBundle *bundle = [NSBundle mainBundle];
    if (bundle) {
        NSString *iconName = [bundle objectForInfoDictionaryKey:@"CFBundleIconFile"];
        if (!iconName || iconName.length == 0) {
            iconName = @"gex";
        }
        NSString *ext = iconName.pathExtension.length > 0 ? iconName.pathExtension : @"icns";
        NSString *base = iconName.stringByDeletingPathExtension;
        NSURL *iconUrl = [bundle URLForResource:base withExtension:ext];
        if (iconUrl) {
            NSImage *bundleIcon = [[[NSImage alloc] initWithContentsOfURL:iconUrl] autorelease];
            if (bundleIcon)
                return bundleIcon;
        }
    }

    constexpr int size = gex::sdl::kAppIconSize;
    constexpr std::size_t total_pixels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    std::vector<std::uint8_t> rgba(total_pixels * 4u, 0);
    std::size_t src = 0;
    std::size_t dst_pixel = 0;
    const std::size_t rle_size = sizeof(gex::sdl::kAppIconRle);
    while (src < rle_size && dst_pixel < total_pixels) {
        const std::uint8_t ctrl = gex::sdl::kAppIconRle[src++];
        if (ctrl >= 128u) {
            const std::size_t run = static_cast<std::size_t>(ctrl - 127u);
            if (src + 4u > rle_size)
                break;
            const std::uint8_t *px = &gex::sdl::kAppIconRle[src];
            src += 4u;
            for (std::size_t k = 0; k < run && dst_pixel < total_pixels; ++k, ++dst_pixel)
                std::memcpy(&rgba[dst_pixel * 4u], px, 4u);
        } else {
            const std::size_t count = static_cast<std::size_t>(ctrl) + 1u;
            for (std::size_t k = 0; k < count && dst_pixel < total_pixels && src + 4u <= rle_size; ++k, ++dst_pixel) {
                std::memcpy(&rgba[dst_pixel * 4u], &gex::sdl::kAppIconRle[src], 4u);
                src += 4u;
            }
        }
    }

    NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc]
        initWithBitmapDataPlanes:nullptr
                      pixelsWide:size
                      pixelsHigh:size
                   bitsPerSample:8
                 samplesPerPixel:4
                        hasAlpha:YES
                        isPlanar:NO
                  colorSpaceName:NSCalibratedRGBColorSpace
                     bytesPerRow:size * 4
                    bitsPerPixel:32] autorelease];
    if (!rep || !rep.bitmapData)
        return nil;
    std::memcpy(rep.bitmapData, rgba.data(), rgba.size());
    NSImage *image = [[[NSImage alloc] initWithSize:NSMakeSize(size, size)] autorelease];
    [image addRepresentation:rep];
    return image;
}

void ensure_app_active() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    static bool initialized = false;
    if (!initialized) {
        if ([NSApp mainMenu] == nil) {
            NSMenu *mainMenu = [[[NSMenu alloc] init] autorelease];
            NSMenuItem *appMenuItem = [[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""] autorelease];
            NSMenu *appMenu = [[[NSMenu alloc] initWithTitle:@"Gex"] autorelease];
            [appMenu addItemWithTitle:@"Quit Gex" action:@selector(terminate:) keyEquivalent:@"q"];
            [appMenuItem setSubmenu:appMenu];
            [mainMenu addItem:appMenuItem];
            [NSApp setMainMenu:mainMenu];
        }
        if (NSImage *icon = load_app_icon()) {
            [NSApp setApplicationIconImage:icon];
        }
        [NSApp finishLaunching];
        initialized = true;
    }
    [NSApp activateIgnoringOtherApps:YES];
}

} // namespace

bool platform_show_asset_prompt(const char *title, const char *message) {
    if (g_quit_requested)
        return false;
    @autoreleasepool {
        ensure_app_active();
        ScopedModalQuitHandler quit_guard;
        NSAlert *alert = [[[NSAlert alloc] init] autorelease];
        alert.alertStyle = NSAlertStyleInformational;
        if (NSApp.applicationIconImage)
            alert.icon = NSApp.applicationIconImage;
        alert.messageText = title ? [NSString stringWithUTF8String:title] : @"Gex";
        alert.informativeText = message ? [NSString stringWithUTF8String:message] : @"";
        [alert addButtonWithTitle:@"OK"];
        [alert addButtonWithTitle:@"Cancel"];
        const NSModalResponse response = [alert runModal];
        if (quit_guard.quit_requested())
            return false;
        return response == NSAlertFirstButtonReturn;
    }
}

void platform_show_asset_error(const char *title, const char *message) {
    if (g_quit_requested)
        return;
    @autoreleasepool {
        ensure_app_active();
        ScopedModalQuitHandler quit_guard;
        NSAlert *alert = [[[NSAlert alloc] init] autorelease];
        alert.alertStyle = NSAlertStyleWarning;
        if (NSApp.applicationIconImage)
            alert.icon = NSApp.applicationIconImage;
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
    if (g_quit_requested)
        return false;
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
        ScopedModalQuitHandler quit_guard(panel);
        const NSModalResponse response = [panel runModal];
        if (quit_guard.quit_requested() || response != NSModalResponseOK)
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
