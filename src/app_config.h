#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <windows.h>

typedef struct Hotkey {
    UINT modifiers;
    UINT vk;
} Hotkey;

typedef struct AppConfig {
    double zoom;
    int fps;
    int window_width;
    int window_height;
    int click_mapping;
    Hotkey toggle_hotkey;
    Hotkey lock_source_hotkey;
    Hotkey exit_hotkey;
    Hotkey zoom_out_hotkey;
    Hotkey zoom_in_hotkey;
    Hotkey window_shrink_hotkey;
    Hotkey window_grow_hotkey;
} AppConfig;

void config_set_defaults(AppConfig *config);
int config_load_file(const char *path, AppConfig *config);
int config_load_wide_file(const wchar_t *path, AppConfig *config);
int config_write_default_file(const char *path, const AppConfig *config);
int config_write_default_wide_file(const wchar_t *path, const AppConfig *config);
int parse_hotkey(const char *text, Hotkey *hotkey);

#endif
