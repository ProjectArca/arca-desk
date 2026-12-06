#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "desk_bridge.h"
#include <string.h>
#include <stdio.h>

#define ARCA_DESK_MAX_IPC 128

typedef struct {
    char channel[64];
    ArcaDeskIpcHandler handler;
} ArcaDeskIpcEntry;

static ArcaDeskIpcEntry g_desk_ipc[ARCA_DESK_MAX_IPC];
static int g_desk_ipc_count = 0;

@interface ArcaDeskDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, WKScriptMessageHandler>
@property (nonatomic, strong) NSWindow* window;
@property (nonatomic, strong) WKWebView* webview;
@end

@implementation ArcaDeskDelegate
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    (void)sender;
    return YES;
}

- (void)userContentController:(WKUserContentController*)userContentController
      didReceiveScriptMessage:(WKScriptMessage*)message {
    (void)userContentController;
    if (![message.body isKindOfClass:[NSDictionary class]]) return;
    NSDictionary* dict = (NSDictionary*)message.body;
    NSString* channel = dict[@"channel"] ?: @"";
    NSString* payload = dict[@"payload"] ?: @"{}";
    NSString* reqId = dict[@"id"] ?: @"0";

    const char* result = arca_desk_ipc_dispatch([channel UTF8String], [payload UTF8String]);
    NSString* jsResult = [NSString stringWithUTF8String:(result ? result : "{}")];
    NSString* cb = [NSString stringWithFormat:@"window.__arca_resolve('%@', %@);", reqId, jsResult];
    dispatch_async(dispatch_get_main_queue(), ^{
        [self.webview evaluateJavaScript:cb completionHandler:nil];
    });
}
@end

typedef struct {
    void* delegate_ptr;
} ArcaMacWindow;

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

        ArcaDeskDelegate* del = [[ArcaDeskDelegate alloc] init];
        [NSApp setDelegate:del];

        NSUInteger style = frameless
            ? NSWindowStyleMaskBorderless
            : (NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable);
        NSRect rect = NSMakeRect(0, 0, width > 0 ? width : 1024, height > 0 ? height : 720);
        NSWindow* win = [[NSWindow alloc] initWithContentRect:rect
                                                    styleMask:style
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
        [win setTitle:[NSString stringWithUTF8String:(title ? title : "Arca Desktop")]];
        [win center];

        WKWebViewConfiguration* cfg = [[WKWebViewConfiguration alloc] init];
        WKUserContentController* ucc = [[WKUserContentController alloc] init];
        [ucc addScriptMessageHandler:del name:@"arca"];
        NSString* bridgeJs =
            @"window.arca = {"
            @"  _seq: 0, _cbs: {},"
            @"  invoke: function(channel, payload) {"
            @"    return new Promise((res) => {"
            @"      const id = String(++this._seq);"
            @"      this._cbs[id] = res;"
            @"      window.webkit.messageHandlers.arca.postMessage({ id, channel, payload: JSON.stringify(payload || {}) });"
            @"    });"
            @"  }"
            @"};"
            @"window.__arca_resolve = function(id, data) {"
            @"  if (window.arca._cbs[id]) { window.arca._cbs[id](data); delete window.arca._cbs[id]; }"
            @"};";
        WKUserScript* script = [[WKUserScript alloc] initWithSource:bridgeJs
                                                      injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                                   forMainFrameOnly:YES];
        [ucc addUserScript:script];
        cfg.userContentController = ucc;

        WKWebView* wv = [[WKWebView alloc] initWithFrame:rect configuration:cfg];
        [win setContentView:wv];
        [win setDelegate:del];

        del.window = win;
        del.webview = wv;

        ArcaMacWindow* handle = (ArcaMacWindow*)calloc(1, sizeof(ArcaMacWindow));
        handle->delegate_ptr = (__bridge_retained void*)del;
        return (int64_t)(intptr_t)handle;
    }
}

int32_t arca_desk_set_title(int64_t win, const char* title) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h || !title) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    [del.window setTitle:[NSString stringWithUTF8String:title]];
    return 0;
}

int32_t arca_desk_resize(int64_t win, int32_t width, int32_t height) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h || width <= 0 || height <= 0) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    NSRect frame = [del.window frame];
    frame.size = NSMakeSize(width, height);
    [del.window setFrame:frame display:YES];
    return 0;
}

int32_t arca_desk_navigate(int64_t win, const char* url) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h || !url) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    NSURL* nsurl = [NSURL URLWithString:[NSString stringWithUTF8String:url]];
    [del.webview loadRequest:[NSURLRequest requestWithURL:nsurl]];
    return 0;
}

int32_t arca_desk_load_html(int64_t win, const char* html) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h || !html) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    [del.webview loadHTMLString:[NSString stringWithUTF8String:html] baseURL:nil];
    return 0;
}

int32_t arca_desk_eval_js(int64_t win, const char* js) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h || !js) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    [del.webview evaluateJavaScript:[NSString stringWithUTF8String:js] completionHandler:nil];
    return 0;
}

int32_t arca_desk_ipc_register(const char* channel, ArcaDeskIpcHandler handler) {
    if (!channel || !handler || g_desk_ipc_count >= ARCA_DESK_MAX_IPC) return -1;
    snprintf(g_desk_ipc[g_desk_ipc_count].channel, 64, "%s", channel);
    g_desk_ipc[g_desk_ipc_count].handler = handler;
    g_desk_ipc_count++;
    return 0;
}

const char* arca_desk_ipc_dispatch(const char* channel, const char* payload_json) {
    if (!channel) return "{\"error\":\"missing channel\"}";
    for (int i = 0; i < g_desk_ipc_count; i++) {
        if (strcmp(g_desk_ipc[i].channel, channel) == 0) {
            return g_desk_ipc[i].handler(channel, payload_json ? payload_json : "{}");
        }
    }
    return "{\"error\":\"unknown ipc channel\"}";
}

int32_t arca_desk_run(int64_t win) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (!h) return -1;
    ArcaDeskDelegate* del = (__bridge ArcaDeskDelegate*)h->delegate_ptr;
    [del.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [NSApp run];
    return 0;
}

void arca_desk_destroy(int64_t win) {
    ArcaMacWindow* h = (ArcaMacWindow*)(intptr_t)win;
    if (h) {
        ArcaDeskDelegate* del = (__bridge_transfer ArcaDeskDelegate*)h->delegate_ptr;
        (void)del;
        free(h);
    }
}
