#import "AppDelegate.h"

#import "MainViewController.h"

@interface AppDelegate ()
@property(nonatomic, strong) NSWindow* window;
@property(nonatomic, strong) MainViewController* viewController;
@end

@implementation AppDelegate

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    [self buildMenu];

    self.viewController = [[MainViewController alloc] init];

    NSWindow* window = [[NSWindow alloc]
        initWithContentRect:NSMakeRect(0, 0, 1280, 800)
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                            NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    window.title = @"云特效 Demo（macOS）";
    window.minSize = NSMakeSize(1260, 720);
    window.contentViewController = self.viewController;
    [window center];
    [window makeKeyAndOrderFront:nil];
    self.window = window;

    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    [self.viewController shutdown];
}

- (void)buildMenu {
    NSMenu* menubar = [[NSMenu alloc] init];

    NSMenuItem* appMenuItem = [[NSMenuItem alloc] init];
    [menubar addItem:appMenuItem];
    NSMenu* appMenu = [[NSMenu alloc] init];
    NSString* appName = [[NSProcessInfo processInfo] processName];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"关于 %@", appName]
                       action:@selector(orderFrontStandardAboutPanel:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"退出 %@", appName]
                       action:@selector(terminate:)
                keyEquivalent:@"q"];
    appMenuItem.submenu = appMenu;

    NSMenuItem* demoMenuItem = [[NSMenuItem alloc] init];
    [menubar addItem:demoMenuItem];
    NSMenu* demoMenu = [[NSMenu alloc] initWithTitle:@"Demo"];
    NSMenuItem* openConfig = [[NSMenuItem alloc] initWithTitle:@"打开配置文件"
                                                       action:@selector(openConfig:)
                                                keyEquivalent:@""];
    openConfig.target = self;
    [demoMenu addItem:openConfig];

    NSMenuItem* screenshot = [[NSMenuItem alloc] initWithTitle:@"保存窗口截图"
                                                       action:@selector(saveScreenshot:)
                                                keyEquivalent:@"s"];
    screenshot.keyEquivalentModifierMask =
        NSEventModifierFlagCommand | NSEventModifierFlagShift;
    screenshot.target = self;
    [demoMenu addItem:screenshot];

    demoMenuItem.submenu = demoMenu;

    [NSApp setMainMenu:menubar];
}

- (void)openConfig:(id)sender {
    NSString* path = [self.viewController configPath];
    if (path.length == 0) {
        NSBeep();
        return;
    }
    [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:path]];
}

- (void)saveScreenshot:(id)sender {
    NSView* view = self.window.contentView;
    if (view == nil) return;
    NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
    NSData* png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    NSString* path = @"/tmp/tcloud_effect_demo.png";
    [png writeToFile:path atomically:YES];
    NSLog(@"screenshot written to %@", path);
}

@end
