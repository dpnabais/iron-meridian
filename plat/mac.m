/* macOS: Cocoa window, Core Animation scaling, AudioQueue output. */
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <QuartzCore/QuartzCore.h>
#include <sys/stat.h>
#include "common.h"

static NSWindow *win; static NSView *view; static CGColorSpaceRef space; static AudioQueueRef aq;
static double next_t; static id activity;

@interface GameView : NSView @end
@implementation GameView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)keyDown:(NSEvent *)e {}
@end
@interface GameDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate> @end
@implementation GameDelegate
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { g_quit = 1; return NSTerminateCancel; }
- (BOOL)windowShouldClose:(NSWindow *)w { g_quit = 1; return NO; }
- (void)windowDidResignKey:(NSNotification *)n { keys_clear(); }
@end
static GameDelegate *del;

static int map_key(unsigned short c) {
    static const signed char L[] = { /* keycode of A..Z */ 0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6 };
    static const signed char D[] = { 29, 18, 19, 20, 21, 23, 22, 26, 28, 25 };
    switch (c) {
        case 126: return K_UP; case 125: return K_DOWN; case 123: return K_LEFT; case 124: return K_RIGHT;
        case 49: return K_SPACE; case 36: case 76: return K_ENTER; case 53: return K_ESC; case 48: return K_TAB; case 103: return K_F11;
    }
    for (int i = 0; i < 26; i++) if (L[i] == c) return K_A + i;
    for (int i = 0; i < 10; i++) if (D[i] == c) return K_0 + i;
    return -1;
}
static void audio_cb(void *u, AudioQueueRef q, AudioQueueBufferRef b) {
    (void)u;
    ring_pull(b->mAudioData, 512);
    b->mAudioDataByteSize = 1024;
    AudioQueueEnqueueBuffer(q, b, 0, NULL);
}
void plat_toggle_full(void) { [win toggleFullScreen:nil]; }
int plat_open(int w, int h) { @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    del = [GameDelegate new]; [NSApp setDelegate:del];
    NSMenu *bar = [NSMenu new], *m = [NSMenu new]; NSMenuItem *it = [NSMenuItem new];
    [bar addItem:it]; [it setSubmenu:m];
    [m addItemWithTitle:@"Quit Iron Meridian" action:@selector(terminate:) keyEquivalent:@"q"];
    [NSApp setMainMenu:bar];
    NSRect s = [[NSScreen mainScreen] visibleFrame];
    int k = 1; while ((k + 1) * w <= s.size.width && (k + 1) * h + 30 <= s.size.height) k++;
    win = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, w * k, h * k)
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO];
    [win setReleasedWhenClosed:NO];
    [win setTitle:@"Iron Meridian"]; [win setDelegate:del]; [win setContentMinSize:NSMakeSize(w, h)];
    [win setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
    view = [[GameView alloc] initWithFrame:NSMakeRect(0, 0, w * k, h * k)];
    [view setWantsLayer:YES];
    view.layer.backgroundColor = CGColorGetConstantColor(kCGColorBlack);
    view.layer.magnificationFilter = kCAFilterNearest;
    view.layer.contentsGravity = kCAGravityResizeAspect;
    [win setContentView:view]; [win center]; [win makeKeyAndOrderFront:nil]; [win makeFirstResponder:view];
    [NSApp finishLaunching]; [NSApp activateIgnoringOtherApps:YES];
    space = CGColorSpaceCreateDeviceRGB();
    activity = [[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiated reason:@"game loop"];
    AudioStreamBasicDescription f = { RATE, kAudioFormatLinearPCM, kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked, 2, 1, 2, 1, 16, 0 };
    if (AudioQueueNewOutput(&f, audio_cb, NULL, NULL, NULL, 0, &aq) == noErr) {
        for (int i = 0; i < 3; i++) { AudioQueueBufferRef b; if (AudioQueueAllocateBuffer(aq, 1024, &b) == noErr) audio_cb(NULL, aq, b); }
        AudioQueueStart(aq, NULL);
    } else aq = NULL;
    next_t = CACurrentMediaTime();
    return 0;
} }
int plat_poll(int32_t *k, size_t n) { @autoreleasepool {
    NSEvent *e;
    while ((e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES])) {
        NSEventType t = [e type];
        int inside = [e window] == win && NSPointInRect([e locationInWindow], [view frame]);
        if (t == NSEventTypeKeyDown || t == NSEventTypeKeyUp) {
            if ([e modifierFlags] & NSEventModifierFlagCommand) {
                if (t == NSEventTypeKeyDown && [e keyCode] == 3) { plat_toggle_full(); continue; }
            } else { if (!(t == NSEventTypeKeyDown && [e isARepeat])) key_ev(map_key([e keyCode]), t == NSEventTypeKeyDown); continue; }
        }
        if (t == NSEventTypeFlagsChanged) {
            NSUInteger m = [e modifierFlags];
            key_ev(K_SHIFT, !!(m & NSEventModifierFlagShift)); key_ev(K_CTRL, !!(m & NSEventModifierFlagControl));
        }
        if (t == NSEventTypeLeftMouseDown && inside) key_ev(K_MB1, 1);
        if (t == NSEventTypeLeftMouseUp) key_ev(K_MB1, 0);
        if (t == NSEventTypeRightMouseDown && inside) key_ev(K_MB2, 1);
        if (t == NSEventTypeRightMouseUp) key_ev(K_MB2, 0);
        if (t == NSEventTypeScrollWheel && inside) {
            static double acc; acc += [e hasPreciseScrollingDeltas] ? [e scrollingDeltaY] / 30.0 : [e scrollingDeltaY];
            if (acc >= 1) { g_wheel = 1; acc = 0; } else if (acc <= -1) { g_wheel = -1; acc = 0; }
        }
        [NSApp sendEvent:e];
    }
    NSPoint p = [win mouseLocationOutsideOfEventStream]; NSSize z = [view frame].size;
    set_mouse((int)p.x, (int)(z.height - p.y), (int)z.width, (int)z.height);
    if (!NSPointInRect(p, [view frame]) || ![win isKeyWindow]) mouse_out();
    fill_input(k, n);
    next_t += 1.0 / 60.0;
    double now = CACurrentMediaTime();
    if (next_t < now - 0.1) next_t = now;
    if (next_t > now) [NSThread sleepForTimeInterval:next_t - now];
    return g_quit || frame_cap();
} }
void plat_present(const uint32_t *p) { @autoreleasepool {
    CFDataRef d = CFDataCreate(NULL, (const UInt8 *)p, FBW * FBH * 4);
    CGDataProviderRef pr = CGDataProviderCreateWithCFData(d);
    CGImageRef im = CGImageCreate(FBW, FBH, 8, 32, FBW * 4, space, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst, pr, NULL, false, kCGRenderingIntentDefault);
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    view.layer.contents = (__bridge id)im;
    [CATransaction commit]; [CATransaction flush];
    CGImageRelease(im); CGDataProviderRelease(pr); CFRelease(d);
} }
int plat_audio_need(void) { int f = (int)ring_fill(); return aq && f < 1500 ? 1500 - f : 0; }
void plat_audio_push(const int16_t *p, size_t n) { ring_push(p, n); }
uint32_t plat_seed(void) { const char *s = getenv("IRON_SEED"); return s ? (uint32_t)atoi(s) : arc4random(); }
static const char *save_path(void) {
    static char b[1100]; const char *h = getenv("HOME");
    snprintf(b, sizeof b, "%s/Library/Application Support/IronMeridian", h ? h : ".");
    mkdir(b, 0755); strncat(b, "/save.dat", sizeof b - strlen(b) - 1); return b;
}
int plat_save(const int32_t *d, size_t n) { return getenv("IRON_BOT") ? 1 : save_file(save_path(), d, n); }
int plat_load(int32_t *d, size_t n) { return load_file(save_path(), d, n); }
int plat_bot(void) { const char *s = getenv("IRON_BOT"); return s ? atoi(s) : 0; }
void plat_note(int t, int a, int b) { if (getenv("IRON_LOG")) fprintf(stderr, "note t=%d a=%d b=%d\n", t, a, b); }
