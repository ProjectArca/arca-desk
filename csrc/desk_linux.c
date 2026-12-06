/* Linux GTK3 + WebKitGTK backend for libs/arca-desk (runtime dlopen binding). */
#include "desk_bridge.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*GCallback)(void);

typedef struct {
    void* gtk_lib;
    void* wk_lib;
    int (*gtk_init_check)(int*, char***);
    void* (*gtk_window_new)(int);
    void (*gtk_window_set_title)(void*, const char*);
    void (*gtk_window_set_default_size)(void*, int, int);
    void (*gtk_window_resize)(void*, int, int);
    void (*gtk_window_set_decorated)(void*, int);
    void (*gtk_container_add)(void*, void*);
    void (*gtk_widget_show_all)(void*);
    void (*gtk_widget_destroy)(void*);
    void (*gtk_main)(void);
    void (*gtk_main_quit)(void);
    unsigned long (*g_signal_connect_data)(void*, const char*, GCallback, void*, void*, int);
    void* (*webkit_web_view_new_with_user_content_manager)(void*);
    void* (*webkit_user_content_manager_new)(void);
    void (*webkit_user_content_manager_add_script)(void*, void*);
    int (*webkit_user_content_manager_register_handler)(void*, const char*);
    void* (*webkit_user_script_new)(const char*, int, int, const char* const*, const char* const*);
    void (*webkit_web_view_load_uri)(void*, const char*);
    void (*webkit_web_view_load_html)(void*, const char*, const char*);
    void (*webkit_web_view_evaluate_javascript)(void*, const char*, long, const char*, const char*, void*, void*, void*);
    char* (*webkit_javascript_result_get_js_value_str)(void*);
    void* (*jsc_value_to_string)(void*);
    void* (*webkit_javascript_result_get_js_value)(void*);
    void (*g_free)(void*);
    int ready;
} GtkWebKitApi;

static GtkWebKitApi g_lin = {0};

static int load_gtk_webkit(void) {
    if (g_lin.ready) return 1;
    g_lin.gtk_lib = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    const char* wk_names[] = { "libwebkit2gtk-4.1.so.0", "libwebkit2gtk-4.0.so.37", NULL };
    for (int i = 0; wk_names[i] && !g_lin.wk_lib; i++) {
        g_lin.wk_lib = dlopen(wk_names[i], RTLD_LAZY | RTLD_GLOBAL);
    }
    if (!g_lin.gtk_lib || !g_lin.wk_lib) return 0;

    g_lin.gtk_init_check = (int (*)(int*, char***))dlsym(g_lin.gtk_lib, "gtk_init_check");
    g_lin.gtk_window_new = (void* (*)(int))dlsym(g_lin.gtk_lib, "gtk_window_new");
    g_lin.gtk_window_set_title = (void (*)(void*, const char*))dlsym(g_lin.gtk_lib, "gtk_window_set_title");
    g_lin.gtk_window_set_default_size = (void (*)(void*, int, int))dlsym(g_lin.gtk_lib, "gtk_window_set_default_size");
    g_lin.gtk_window_resize = (void (*)(void*, int, int))dlsym(g_lin.gtk_lib, "gtk_window_resize");
    g_lin.gtk_window_set_decorated = (void (*)(void*, int))dlsym(g_lin.gtk_lib, "gtk_window_set_decorated");
    g_lin.gtk_container_add = (void (*)(void*, void*))dlsym(g_lin.gtk_lib, "gtk_container_add");
    g_lin.gtk_widget_show_all = (void (*)(void*))dlsym(g_lin.gtk_lib, "gtk_widget_show_all");
    g_lin.gtk_widget_destroy = (void (*)(void*))dlsym(g_lin.gtk_lib, "gtk_widget_destroy");
    g_lin.gtk_main = (void (*)(void))dlsym(g_lin.gtk_lib, "gtk_main");
    g_lin.gtk_main_quit = (void (*)(void))dlsym(g_lin.gtk_lib, "gtk_main_quit");
    g_lin.g_signal_connect_data = (unsigned long (*)(void*, const char*, GCallback, void*, void*, int))dlsym(g_lin.gtk_lib, "g_signal_connect_data");
    g_lin.g_free = (void (*)(void*))dlsym(g_lin.gtk_lib, "g_free");

    g_lin.webkit_web_view_new_with_user_content_manager = (void* (*)(void*))dlsym(g_lin.wk_lib, "webkit_web_view_new_with_user_content_manager");
    g_lin.webkit_user_content_manager_new = (void* (*)(void))dlsym(g_lin.wk_lib, "webkit_user_content_manager_new");
    g_lin.webkit_user_content_manager_add_script = (void (*)(void*, void*))dlsym(g_lin.wk_lib, "webkit_user_content_manager_add_script");
    g_lin.webkit_user_content_manager_register_handler = (int (*)(void*, const char*))dlsym(g_lin.wk_lib, "webkit_user_content_manager_register_script_message_handler");
    g_lin.webkit_user_script_new = (void* (*)(const char*, int, int, const char* const*, const char* const*))dlsym(g_lin.wk_lib, "webkit_user_script_new");
    g_lin.webkit_web_view_load_uri = (void (*)(void*, const char*))dlsym(g_lin.wk_lib, "webkit_web_view_load_uri");
    g_lin.webkit_web_view_load_html = (void (*)(void*, const char*, const char*))dlsym(g_lin.wk_lib, "webkit_web_view_load_html");
    g_lin.webkit_web_view_evaluate_javascript = (void (*)(void*, const char*, long, const char*, const char*, void*, void*, void*))dlsym(g_lin.wk_lib, "webkit_web_view_evaluate_javascript");
    g_lin.webkit_javascript_result_get_js_value = (void* (*)(void*))dlsym(g_lin.wk_lib, "webkit_javascript_result_get_js_value");
    g_lin.jsc_value_to_string = (void* (*)(void*))dlsym(g_lin.wk_lib, "jsc_value_to_string");

    if (!g_lin.gtk_init_check || !g_lin.gtk_window_new || !g_lin.webkit_web_view_new_with_user_content_manager) {
        return 0;
    }
    g_lin.gtk_init_check(NULL, NULL);
    g_lin.ready = 1;
    return 1;
}

typedef struct {
    void* window;
    void* webview;
    void* ucm;
} ArcaLinuxWindow;

static void extract_json_field(const char* json, const char* key, char* out, size_t cap) {
    out[0] = '\0';
    if (!json || !key) return;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char* p = strstr(json, pat);
    if (!p) return;
    p += strlen(pat);
    size_t n = 0;
    while (*p && *p != '"' && n + 1 < cap) {
        if (*p == '\\' && p[1]) p++;
        out[n++] = *p++;
    }
    out[n] = '\0';
}

static void on_linux_script_message(void* ucm, void* js_res, void* user_data) {
    (void)ucm;
    ArcaLinuxWindow* w = (ArcaLinuxWindow*)user_data;
    if (!w || !g_lin.webkit_javascript_result_get_js_value || !g_lin.jsc_value_to_string) return;
    void* jsc_val = g_lin.webkit_javascript_result_get_js_value(js_res);
    char* raw = (char*)g_lin.jsc_value_to_string(jsc_val);
    if (!raw) return;

    char req_id[64], channel[64], payload[4096];
    extract_json_field(raw, "id", req_id, sizeof(req_id));
    extract_json_field(raw, "channel", channel, sizeof(channel));
    extract_json_field(raw, "payload", payload, sizeof(payload));
    const char* res = arca_desk_ipc_dispatch(channel, payload[0] ? payload : "{}");
    size_t cb_cap = strlen(res ? res : "{}") + 128;
    char* cb = (char*)malloc(cb_cap);
    if (cb) {
        snprintf(cb, cb_cap, "window.__arca_resolve('%s', %s);", req_id[0] ? req_id : "0", res ? res : "{}");
        arca_desk_eval_js((int64_t)(intptr_t)w, cb);
        free(cb);
    }
    if (g_lin.g_free) g_lin.g_free(raw);
}

static void on_linux_destroy(void* widget, void* user_data) {
    (void)widget; (void)user_data;
    if (g_lin.gtk_main_quit) g_lin.gtk_main_quit();
}

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless) {
    if (!load_gtk_webkit()) return 0;
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)calloc(1, sizeof(ArcaLinuxWindow));
    if (!h) return 0;
    h->window = g_lin.gtk_window_new(0);
    g_lin.gtk_window_set_title(h->window, title ? title : "Arca Desktop");
    g_lin.gtk_window_set_default_size(h->window, width > 0 ? width : 1024, height > 0 ? height : 720);
    if (frameless && g_lin.gtk_window_set_decorated) g_lin.gtk_window_set_decorated(h->window, 0);

    h->ucm = g_lin.webkit_user_content_manager_new();
    static const char* bridge_js =
        "window.arca={"
        "_seq:0,_cbs:{},"
        "invoke:function(ch,pl){return new Promise(function(res){"
        "var id=String(++window.arca._seq);window.arca._cbs[id]=res;"
        "window.webkit.messageHandlers.arca.postMessage(JSON.stringify({id:id,channel:ch,payload:JSON.stringify(pl||{})}));"
        "});}"
        "};"
        "window.__arca_resolve=function(id,d){if(window.arca._cbs[id]){window.arca._cbs[id](d);delete window.arca._cbs[id];}};";
    if (g_lin.webkit_user_script_new && g_lin.webkit_user_content_manager_add_script) {
        void* script = g_lin.webkit_user_script_new(bridge_js, 0, 0, NULL, NULL);
        g_lin.webkit_user_content_manager_add_script(h->ucm, script);
    }
    if (g_lin.webkit_user_content_manager_register_handler) {
        g_lin.webkit_user_content_manager_register_handler(h->ucm, "arca");
    }
    h->webview = g_lin.webkit_web_view_new_with_user_content_manager(h->ucm);
    if (g_lin.g_signal_connect_data) {
        g_lin.g_signal_connect_data(h->ucm, "script-message-received::arca", (GCallback)on_linux_script_message, h, NULL, 0);
        g_lin.g_signal_connect_data(h->window, "destroy", (GCallback)on_linux_destroy, h, NULL, 0);
    }
    g_lin.gtk_container_add(h->window, h->webview);
    return (int64_t)(intptr_t)h;
}

int32_t arca_desk_set_title(int64_t win, const char* title) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || !title || !g_lin.gtk_window_set_title) return -1;
    g_lin.gtk_window_set_title(h->window, title);
    return 0;
}

int32_t arca_desk_resize(int64_t win, int32_t width, int32_t height) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || width <= 0 || height <= 0 || !g_lin.gtk_window_resize) return -1;
    g_lin.gtk_window_resize(h->window, width, height);
    return 0;
}

int32_t arca_desk_navigate(int64_t win, const char* url) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || !url || !g_lin.webkit_web_view_load_uri) return -1;
    g_lin.webkit_web_view_load_uri(h->webview, url);
    return 0;
}

int32_t arca_desk_load_html(int64_t win, const char* html) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || !html || !g_lin.webkit_web_view_load_html) return -1;
    g_lin.webkit_web_view_load_html(h->webview, html, NULL);
    return 0;
}

int32_t arca_desk_eval_js(int64_t win, const char* js) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || !js || !g_lin.webkit_web_view_evaluate_javascript) return -1;
    g_lin.webkit_web_view_evaluate_javascript(h->webview, js, -1, NULL, NULL, NULL, NULL, NULL);
    return 0;
}

int32_t arca_desk_run(int64_t win) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (!h || !g_lin.gtk_widget_show_all || !g_lin.gtk_main) return -1;
    g_lin.gtk_widget_show_all(h->window);
    g_lin.gtk_main();
    return 0;
}

void arca_desk_destroy(int64_t win) {
    ArcaLinuxWindow* h = (ArcaLinuxWindow*)(intptr_t)win;
    if (h) {
        if (h->window && g_lin.gtk_widget_destroy) g_lin.gtk_widget_destroy(h->window);
        free(h);
    }
}
