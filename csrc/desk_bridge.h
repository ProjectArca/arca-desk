#ifndef ARCA_DESK_BRIDGE_H
#define ARCA_DESK_BRIDGE_H

#include <stdint.h>

typedef const char* (*ArcaDeskIpcHandler)(const char* channel, const char* payload_json);

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless);
int32_t arca_desk_set_title(int64_t win, const char* title);
int32_t arca_desk_resize(int64_t win, int32_t width, int32_t height);
int32_t arca_desk_navigate(int64_t win, const char* url);
int32_t arca_desk_load_html(int64_t win, const char* html);
int32_t arca_desk_eval_js(int64_t win, const char* js);
int32_t arca_desk_ipc_register(const char* channel, ArcaDeskIpcHandler handler);
const char* arca_desk_ipc_dispatch(const char* channel, const char* payload_json);
char* arca_desk_format_resolve_js(const char* req_id, const char* json_result);
int32_t arca_desk_run(int64_t win);
void arca_desk_destroy(int64_t win);

#endif
