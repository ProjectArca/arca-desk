/* Windows Win32 + WebView2 COM backend for libs/arca-desk. */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include "desk_bridge.h"
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal WebView2 C vtable declarations (runtime-loaded via WebView2Loader.dll). */
typedef struct ICoreWebView2 ICoreWebView2;
typedef struct ICoreWebView2Controller ICoreWebView2Controller;
typedef struct ICoreWebView2Environment ICoreWebView2Environment;
typedef struct ICoreWebView2WebMessageReceivedEventArgs ICoreWebView2WebMessageReceivedEventArgs;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void*);
    ULONG   (STDMETHODCALLTYPE *Release)(void*);
} ArcaIUnknownVtbl;

typedef HRESULT (STDMETHODCALLTYPE *CreateWV2EnvFn)(
    LPCWSTR browserExecutableFolder, LPCWSTR userDataFolder, void* envOptions, void* handler);

typedef struct {
    HWND hwnd;
    ICoreWebView2Controller* controller;
    ICoreWebView2* webview;
    char* pending_html;
    char* pending_url;
} ArcaWinWindow;

static wchar_t* to_wide(const char* utf8) {
    if (!utf8) return _wcsdup(L"");
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    wchar_t* w = (wchar_t*)calloc((size_t)len + 1, sizeof(wchar_t));
    if (w) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, len);
    return w;
}

static char* to_utf8(const wchar_t* wide) {
    if (!wide) return _strdup("");
    int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    char* s = (char*)calloc((size_t)len + 1, sizeof(char));
    if (s) WideCharToMultiByte(CP_UTF8, 0, wide, -1, s, len, NULL, NULL);
    return s;
}

static void wv2_navigate_str(ICoreWebView2* wv, const wchar_t* html) {
    /* ICoreWebView2::NavigateToString is vtable slot 6 after IUnknown (3) + get_Settings..Stop -> Navigate=5, NavigateToString=6 */
    void** vtbl = *(void***)wv;
    typedef HRESULT (STDMETHODCALLTYPE *NavStrFn)(ICoreWebView2*, LPCWSTR);
    ((NavStrFn)vtbl[6])(wv, html);
}

static void wv2_navigate(ICoreWebView2* wv, const wchar_t* url) {
    void** vtbl = *(void***)wv;
    typedef HRESULT (STDMETHODCALLTYPE *NavFn)(ICoreWebView2*, LPCWSTR);
    ((NavFn)vtbl[5])(wv, url);
}

static void wv2_eval(ICoreWebView2* wv, const wchar_t* js) {
    /* ICoreWebView2::ExecuteScript = slot 29 */
    void** vtbl = *(void***)wv;
    typedef HRESULT (STDMETHODCALLTYPE *ExecFn)(ICoreWebView2*, LPCWSTR, void*);
    ((ExecFn)vtbl[29])(wv, js, NULL);
}

static void wv2_add_init_script(ICoreWebView2* wv, const wchar_t* js) {
    /* ICoreWebView2::AddScriptToExecuteOnDocumentCreated = slot 27 */
    void** vtbl = *(void***)wv;
    typedef HRESULT (STDMETHODCALLTYPE *AddScriptFn)(ICoreWebView2*, LPCWSTR, void*);
    ((AddScriptFn)vtbl[27])(wv, js, NULL);
}

static void wv2_put_bounds(ICoreWebView2Controller* ctrl, RECT rc) {
    /* ICoreWebView2Controller::put_Bounds = slot 6 */
    void** vtbl = *(void***)ctrl;
    typedef HRESULT (STDMETHODCALLTYPE *BoundsFn)(ICoreWebView2Controller*, RECT);
    ((BoundsFn)vtbl[6])(ctrl, rc);
}

typedef struct {
    void* vtbl;
    ArcaWinWindow* win;
} ArcaComHandler;

static HRESULT STDMETHODCALLTYPE handler_qi(void* self, REFIID riid, void** ppv) {
    (void)riid;
    *ppv = self;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE handler_addref(void* self) { (void)self; return 1; }
static ULONG STDMETHODCALLTYPE handler_release(void* self) { (void)self; return 1; }

static HRESULT STDMETHODCALLTYPE on_web_message(void* self, ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
    (void)self;
    void** avtbl = *(void***)args;
    typedef HRESULT (STDMETHODCALLTYPE *GetMsgFn)(ICoreWebView2WebMessageReceivedEventArgs*, LPWSTR*);
    LPWSTR wmsg = NULL;
    if (SUCCEEDED(((GetMsgFn)avtbl[4])(args, &wmsg)) && wmsg) {
        char* raw = to_utf8(wmsg);
        char req_id[64] = "0", channel[64] = "", payload[4096] = "{}";
        const char* sep1 = raw ? strchr(raw, '|') : NULL;
        const char* sep2 = sep1 ? strchr(sep1 + 1, '|') : NULL;
        if (sep1 && sep2) {
            size_t l1 = (size_t)(sep1 - raw); if (l1 >= sizeof(req_id)) l1 = sizeof(req_id) - 1;
            memcpy(req_id, raw, l1); req_id[l1] = '\0';
            size_t l2 = (size_t)(sep2 - (sep1 + 1)); if (l2 >= sizeof(channel)) l2 = sizeof(channel) - 1;
            memcpy(channel, sep1 + 1, l2); channel[l2] = '\0';
            snprintf(payload, sizeof(payload), "%s", sep2 + 1);
        }
        const char* res = arca_desk_ipc_dispatch(channel, payload);
        size_t jcap = strlen(res ? res : "{}") + 128;
        char* js = (char*)malloc(jcap);
        if (js) {
            snprintf(js, jcap, "window.__arca_resolve('%s', %s);", req_id, res ? res : "{}");
            wchar_t* wjs = to_wide(js);
            wv2_eval(sender, wjs);
            free(wjs);
            free(js);
        }
        free(raw);
    }
    return S_OK;
}

static void* g_msg_handler_vtbl[4] = {
    (void*)handler_qi, (void*)handler_addref, (void*)handler_release, (void*)on_web_message
};

static HRESULT STDMETHODCALLTYPE on_ctrl_created(void* self, HRESULT res, ICoreWebView2Controller* ctrl) {
    ArcaComHandler* ch = (ArcaComHandler*)self;
    if (FAILED(res) || !ctrl || !ch->win) return res;
    ch->win->controller = ctrl;
    void** cvtbl = *(void***)ctrl;
    ((ArcaIUnknownVtbl*)cvtbl)->AddRef(ctrl);
    /* ICoreWebView2Controller::get_CoreWebView2 = slot 25 */
    typedef HRESULT (STDMETHODCALLTYPE *GetWV2Fn)(ICoreWebView2Controller*, ICoreWebView2**);
    ((GetWV2Fn)cvtbl[25])(ctrl, &ch->win->webview);
    RECT rc; GetClientRect(ch->win->hwnd, &rc);
    wv2_put_bounds(ctrl, rc);
    if (ch->win->webview) {
        static const wchar_t* bridge_js =
            L"window.arca={_seq:0,_cbs:{},invoke:function(ch,pl){return new Promise(function(res){"
            L"var id=String(++window.arca._seq);window.arca._cbs[id]=res;"
            L"window.chrome.webview.postMessage(id+'|'+ch+'|'+JSON.stringify(pl||{}));"
            L"});}};window.__arca_resolve=function(id,d){if(window.arca._cbs[id]){window.arca._cbs[id](d);delete window.arca._cbs[id];}};";
        wv2_add_init_script(ch->win->webview, bridge_js);
        ArcaComHandler* mh = (ArcaComHandler*)calloc(1, sizeof(ArcaComHandler));
        mh->vtbl = g_msg_handler_vtbl; mh->win = ch->win;
        void** wvtbl = *(void***)ch->win->webview;
        typedef HRESULT (STDMETHODCALLTYPE *AddMsgFn)(ICoreWebView2*, void*, int64_t*);
        int64_t tok = 0;
        ((AddMsgFn)wvtbl[37])(ch->win->webview, mh, &tok);
        if (ch->win->pending_html) {
            wchar_t* wh = to_wide(ch->win->pending_html);
            wv2_navigate_str(ch->win->webview, wh);
            free(wh); free(ch->win->pending_html); ch->win->pending_html = NULL;
        } else if (ch->win->pending_url) {
            wchar_t* wu = to_wide(ch->win->pending_url);
            wv2_navigate(ch->win->webview, wu);
            free(wu); free(ch->win->pending_url); ch->win->pending_url = NULL;
        }
    }
    return S_OK;
}

static void* g_ctrl_handler_vtbl[4] = {
    (void*)handler_qi, (void*)handler_addref, (void*)handler_release, (void*)on_ctrl_created
};

static HRESULT STDMETHODCALLTYPE on_env_created(void* self, HRESULT res, ICoreWebView2Environment* env) {
    ArcaComHandler* eh = (ArcaComHandler*)self;
    if (FAILED(res) || !env || !eh->win) return res;
    ArcaComHandler* ch = (ArcaComHandler*)calloc(1, sizeof(ArcaComHandler));
    ch->vtbl = g_ctrl_handler_vtbl; ch->win = eh->win;
    void** evtbl = *(void***)env;
    typedef HRESULT (STDMETHODCALLTYPE *CreateCtrlFn)(ICoreWebView2Environment*, HWND, void*);
    return ((CreateCtrlFn)evtbl[3])(env, eh->win->hwnd, ch);
}

static void* g_env_handler_vtbl[4] = {
    (void*)handler_qi, (void*)handler_addref, (void*)handler_release, (void*)on_env_created
};

static LRESULT CALLBACK arca_win_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ArcaWinWindow* win = (ArcaWinWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_SIZE:
        if (win && win->controller) {
            RECT rc; GetClientRect(hwnd, &rc);
            wv2_put_bounds(win->controller, rc);
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless) {
    CoInitializeEx(NULL, 2 /* COINIT_APARTMENTTHREADED */);
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = arca_win_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArcaDeskWindow";
    RegisterClassW(&wc);

    wchar_t* wtitle = to_wide(title ? title : "Arca Desktop");
    DWORD style = frameless ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    HWND hwnd = CreateWindowExW(0, L"ArcaDeskWindow", wtitle, style, CW_USEDEFAULT, CW_USEDEFAULT,
                                width > 0 ? width : 1024, height > 0 ? height : 720, NULL, NULL, hInst, NULL);
    free(wtitle);
    if (!hwnd) return 0;

    ArcaWinWindow* w = (ArcaWinWindow*)calloc(1, sizeof(ArcaWinWindow));
    w->hwnd = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)w);

    HMODULE loader = LoadLibraryW(L"WebView2Loader.dll");
    if (loader) {
        CreateWV2EnvFn create_env = (CreateWV2EnvFn)GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions");
        if (create_env) {
            ArcaComHandler* eh = (ArcaComHandler*)calloc(1, sizeof(ArcaComHandler));
            eh->vtbl = g_env_handler_vtbl; eh->win = w;
            create_env(NULL, NULL, NULL, eh);
        }
    }
    return (int64_t)(intptr_t)w;
}

int32_t arca_desk_set_title(int64_t win, const char* title) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || !title) return -1;
    wchar_t* wt = to_wide(title);
    SetWindowTextW(w->hwnd, wt);
    free(wt);
    return 0;
}

int32_t arca_desk_resize(int64_t win, int32_t width, int32_t height) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || width <= 0 || height <= 0) return -1;
    SetWindowPos(w->hwnd, NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
    return 0;
}

int32_t arca_desk_navigate(int64_t win, const char* url) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || !url) return -1;
    if (w->webview) {
        wchar_t* wu = to_wide(url);
        wv2_navigate(w->webview, wu);
        free(wu);
    } else {
        free(w->pending_url);
        w->pending_url = _strdup(url);
    }
    return 0;
}

int32_t arca_desk_load_html(int64_t win, const char* html) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || !html) return -1;
    if (w->webview) {
        wchar_t* wh = to_wide(html);
        wv2_navigate_str(w->webview, wh);
        free(wh);
    } else {
        free(w->pending_html);
        w->pending_html = _strdup(html);
    }
    return 0;
}

int32_t arca_desk_eval_js(int64_t win, const char* js) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || !js || !w->webview) return -1;
    wchar_t* wjs = to_wide(js);
    wv2_eval(w->webview, wjs);
    free(wjs);
    return 0;
}

int32_t arca_desk_run(int64_t win) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (!w || !w->hwnd) return -1;
    ShowWindow(w->hwnd, SW_SHOW);
    UpdateWindow(w->hwnd);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

void arca_desk_destroy(int64_t win) {
    ArcaWinWindow* w = (ArcaWinWindow*)(intptr_t)win;
    if (w) {
        if (w->hwnd) DestroyWindow(w->hwnd);
        free(w->pending_html);
        free(w->pending_url);
        free(w);
    }
}
