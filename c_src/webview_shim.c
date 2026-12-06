#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define ARCA_DESK_MAX_IPC 128

typedef const char* (*ArcaIpcHandlerFn)(const char* payload_json);

typedef struct {
    char channel[64];
    ArcaIpcHandlerFn handler;
} ArcaIpcBinding;

typedef struct {
    char title[256];
    int32_t width;
    int32_t height;
    int32_t frameless;
    int32_t always_on_top;
    int32_t resizable;
    char current_url[512];
    int32_t running;
    int32_t tray_active;
} ArcaDeskWindowState;

static ArcaIpcBinding g_ipc_bindings[ARCA_DESK_MAX_IPC];
static int g_ipc_count = 0;

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)calloc(1, sizeof(ArcaDeskWindowState));
    if (!st) return 0;
    snprintf(st->title, sizeof(st->title), "%s", title ? title : "Arca App");
    st->width = width > 0 ? width : 1024;
    st->height = height > 0 ? height : 768;
    st->frameless = frameless;
    st->resizable = 1;
    st->running = 0;
    return (int64_t)(intptr_t)st;
}

int32_t arca_desk_set_title(int64_t win, const char* title) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st || !title) return -1;
    snprintf(st->title, sizeof(st->title), "%s", title);
    return 0;
}

int32_t arca_desk_resize(int64_t win, int32_t width, int32_t height) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st || width <= 0 || height <= 0) return -1;
    st->width = width;
    st->height = height;
    return 0;
}

int32_t arca_desk_set_tray(int64_t win, int32_t enabled) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st) return -1;
    st->tray_active = enabled ? 1 : 0;
    return 0;
}

int32_t arca_desk_navigate(int64_t win, const char* url) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st || !url) return -1;
    snprintf(st->current_url, sizeof(st->current_url), "%s", url);
    return 0;
}

int32_t arca_desk_ipc_register(const char* channel, ArcaIpcHandlerFn handler) {
    if (!channel || !handler || g_ipc_count >= ARCA_DESK_MAX_IPC) return -1;
    snprintf(g_ipc_bindings[g_ipc_count].channel, sizeof(g_ipc_bindings[g_ipc_count].channel), "%s", channel);
    g_ipc_bindings[g_ipc_count].handler = handler;
    g_ipc_count++;
    return 0;
}

const char* arca_desk_ipc_dispatch(const char* channel, const char* payload_json) {
    if (!channel) return "{\"error\":\"missing channel\"}";
    for (int i = 0; i < g_ipc_count; i++) {
        if (strcmp(g_ipc_bindings[i].channel, channel) == 0) {
            return g_ipc_bindings[i].handler(payload_json ? payload_json : "{}");
        }
    }
    return "{\"error\":\"unknown ipc channel\"}";
}

int32_t arca_desk_eval_js(int64_t win, const char* js) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st || !js) return -1;
    return 0;
}

int32_t arca_desk_run(int64_t win) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (!st) return -1;
    st->running = 1;
    return 0;
}

void arca_desk_destroy(int64_t win) {
    ArcaDeskWindowState* st = (ArcaDeskWindowState*)(intptr_t)win;
    if (st) free(st);
}
