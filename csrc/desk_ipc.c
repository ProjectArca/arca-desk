#include "desk_bridge.h"
#include <stdio.h>
#include <string.h>

#define ARCA_DESK_MAX_IPC 128

typedef struct {
    char channel[64];
    ArcaDeskIpcHandler handler;
} ArcaDeskIpcEntry;

static ArcaDeskIpcEntry g_desk_ipc[ARCA_DESK_MAX_IPC];
static int g_desk_ipc_count = 0;

int32_t arca_desk_ipc_register(const char* channel, ArcaDeskIpcHandler handler) {
    if (!channel || !handler) return -1;
    for (int i = 0; i < g_desk_ipc_count; i++) {
        if (strcmp(g_desk_ipc[i].channel, channel) == 0) {
            g_desk_ipc[i].handler = handler;
            return 0;
        }
    }
    if (g_desk_ipc_count >= ARCA_DESK_MAX_IPC) return -1;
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
