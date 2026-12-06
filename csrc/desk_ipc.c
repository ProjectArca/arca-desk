#include "desk_bridge.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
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

char* arca_desk_format_resolve_js(const char* req_id, const char* json_result) {
    char safe_id[36];
    size_t id_len = 0;
    if (req_id) {
        for (size_t i = 0; req_id[i] && id_len < 32; i++) {
            unsigned char c = (unsigned char)req_id[i];
            if (isalnum(c) || c == '_' || c == '-') safe_id[id_len++] = (char)c;
        }
    }
    if (id_len == 0) { safe_id[0] = '0'; id_len = 1; }
    safe_id[id_len] = '\0';

    const char* res = (json_result && json_result[0]) ? json_result : "{}";
    size_t rlen = strlen(res);
    size_t cap = rlen * 6 + 96;
    char* out = (char*)malloc(cap);
    if (!out) return NULL;
    int head = snprintf(out, cap, "window.__arca_resolve('%s', JSON.parse(\"", safe_id);
    size_t pos = (head > 0) ? (size_t)head : 0;
    for (size_t i = 0; i < rlen && pos + 8 < cap; i++) {
        unsigned char c = (unsigned char)res[i];
        if (c == '\\' || c == '"' || c == '\'') {
            pos += (size_t)snprintf(out + pos, cap - pos, "\\u%04x", (unsigned int)c);
        } else if (c == '\n') {
            memcpy(out + pos, "\\n", 2); pos += 2;
        } else if (c == '\r') {
            memcpy(out + pos, "\\r", 2); pos += 2;
        } else if (c == '\t') {
            memcpy(out + pos, "\\t", 2); pos += 2;
        } else if (c < 0x20 || c == '<' || c == '>' || c == '&') {
            pos += (size_t)snprintf(out + pos, cap - pos, "\\u%04x", (unsigned int)c);
        } else {
            out[pos++] = (char)c;
        }
    }
    snprintf(out + pos, cap - pos, "\"));");
    return out;
}
