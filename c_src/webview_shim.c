#include <stdint.h>
#include <stdio.h>

int64_t arca_desk_window_create(const char* title, int32_t width, int32_t height, int32_t frameless) {
    (void)title; (void)width; (void)height; (void)frameless;
    return 1;
}

int32_t arca_desk_navigate(int64_t win, const char* url) {
    (void)win; (void)url;
    return 0;
}

int32_t arca_desk_eval_js(int64_t win, const char* js) {
    (void)win; (void)js;
    return 0;
}

int32_t arca_desk_run(int64_t win) {
    (void)win;
    return 0;
}
