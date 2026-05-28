#include "app_config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ascii_equal_ignore_case(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        if (toupper(ca) != toupper(cb)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static char *trim_ascii(char *text) {
    char *end;
    while (*text != '\0' && isspace((unsigned char)*text)) {
        text++;
    }
    if (*text == '\0') {
        return text;
    }

    end = text + strlen(text) - 1;
    while (end >= text && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
    return text;
}

static int parse_integer(const char *text, int *out_value) {
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text) {
        return 0;
    }
    end = trim_ascii(end);
    if (*end != '\0') {
        return 0;
    }
    *out_value = (int)value;
    return 1;
}

static int parse_double_value(const char *text, double *out_value) {
    char *end = NULL;
    double value = strtod(text, &end);
    if (end == text) {
        return 0;
    }
    end = trim_ascii(end);
    if (*end != '\0') {
        return 0;
    }
    *out_value = value;
    return 1;
}

static int parse_bool_value(const char *text, int *out_value) {
    if (ascii_equal_ignore_case(text, "true") ||
        ascii_equal_ignore_case(text, "yes") ||
        strcmp(text, "1") == 0 ||
        ascii_equal_ignore_case(text, "on")) {
        *out_value = 1;
        return 1;
    }
    if (ascii_equal_ignore_case(text, "false") ||
        ascii_equal_ignore_case(text, "no") ||
        strcmp(text, "0") == 0 ||
        ascii_equal_ignore_case(text, "off")) {
        *out_value = 0;
        return 1;
    }
    return 0;
}

static int parse_vk_token(const char *token, UINT *vk) {
    size_t length = strlen(token);
    if (length == 1 && isalnum((unsigned char)token[0])) {
        *vk = (UINT)toupper((unsigned char)token[0]);
        return 1;
    }
    if ((token[0] == 'F' || token[0] == 'f') && length >= 2) {
        char *end = NULL;
        long index = strtol(token + 1, &end, 10);
        if (*end == '\0' && index >= 1 && index <= 24) {
            *vk = (UINT)(VK_F1 + index - 1);
            return 1;
        }
    }
    if (ascii_equal_ignore_case(token, "Plus")) {
        *vk = VK_OEM_PLUS;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Minus")) {
        *vk = VK_OEM_MINUS;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Esc") || ascii_equal_ignore_case(token, "Escape")) {
        *vk = VK_ESCAPE;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Space")) {
        *vk = VK_SPACE;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Tab")) {
        *vk = VK_TAB;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Enter") || ascii_equal_ignore_case(token, "Return")) {
        *vk = VK_RETURN;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Backspace")) {
        *vk = VK_BACK;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Left")) {
        *vk = VK_LEFT;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Right")) {
        *vk = VK_RIGHT;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Up")) {
        *vk = VK_UP;
        return 1;
    }
    if (ascii_equal_ignore_case(token, "Down")) {
        *vk = VK_DOWN;
        return 1;
    }
    return 0;
}

int parse_hotkey(const char *text, Hotkey *hotkey) {
    char buffer[128];
    char *token = NULL;
    char *context = NULL;
    Hotkey parsed = {0, 0};

    if (text == NULL || hotkey == NULL || strlen(text) >= sizeof(buffer)) {
        return 0;
    }

    strcpy(buffer, text);
    token = strtok_s(buffer, "+", &context);
    while (token != NULL) {
        char *part = trim_ascii(token);
        if (*part == '\0') {
            return 0;
        }

        if (ascii_equal_ignore_case(part, "Ctrl") || ascii_equal_ignore_case(part, "Control")) {
            parsed.modifiers |= MOD_CONTROL;
        } else if (ascii_equal_ignore_case(part, "Alt")) {
            parsed.modifiers |= MOD_ALT;
        } else if (ascii_equal_ignore_case(part, "Shift")) {
            parsed.modifiers |= MOD_SHIFT;
        } else if (ascii_equal_ignore_case(part, "Win") ||
                   ascii_equal_ignore_case(part, "Windows")) {
            parsed.modifiers |= MOD_WIN;
        } else {
            UINT vk = 0;
            if (parsed.vk != 0 || !parse_vk_token(part, &vk)) {
                return 0;
            }
            parsed.vk = vk;
        }

        token = strtok_s(NULL, "+", &context);
    }

    if (parsed.vk == 0) {
        return 0;
    }
    *hotkey = parsed;
    return 1;
}

void config_set_defaults(AppConfig *config) {
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->zoom = 2.0;
    config->fps = 30;
    config->window_width = 520;
    config->window_height = 320;
    config->click_mapping = 1;

    parse_hotkey("Ctrl+Alt+W", &config->toggle_hotkey);
    parse_hotkey("Ctrl+Alt+E", &config->lock_source_hotkey);
    parse_hotkey("Ctrl+Alt+Q", &config->exit_hotkey);
    parse_hotkey("Ctrl+Alt+A", &config->zoom_out_hotkey);
    parse_hotkey("Ctrl+Alt+S", &config->zoom_in_hotkey);
    parse_hotkey("Ctrl+Alt+D", &config->window_shrink_hotkey);
    parse_hotkey("Ctrl+Alt+F", &config->window_grow_hotkey);
}

static void remove_inline_comment(char *line) {
    char *semi = strchr(line, ';');
    char *hash = strchr(line, '#');
    char *comment = NULL;

    if (semi != NULL && hash != NULL) {
        comment = semi < hash ? semi : hash;
    } else if (semi != NULL) {
        comment = semi;
    } else {
        comment = hash;
    }

    if (comment != NULL) {
        *comment = '\0';
    }
}

static void apply_config_entry(AppConfig *config, const char *key, const char *value) {
    int int_value = 0;
    double double_value = 0.0;
    Hotkey hotkey;

    if (ascii_equal_ignore_case(key, "zoom") && parse_double_value(value, &double_value)) {
        if (double_value >= 1.1 && double_value <= 8.0) {
            config->zoom = double_value;
        }
    } else if (ascii_equal_ignore_case(key, "fps") && parse_integer(value, &int_value)) {
        if (int_value >= 5 && int_value <= 60) {
            config->fps = int_value;
        }
    } else if (ascii_equal_ignore_case(key, "window_width") && parse_integer(value, &int_value)) {
        if (int_value >= 180 && int_value <= 2000) {
            config->window_width = int_value;
        }
    } else if (ascii_equal_ignore_case(key, "window_height") && parse_integer(value, &int_value)) {
        if (int_value >= 120 && int_value <= 1600) {
            config->window_height = int_value;
        }
    } else if (ascii_equal_ignore_case(key, "click_mapping") && parse_bool_value(value, &int_value)) {
        config->click_mapping = int_value;
    } else if (ascii_equal_ignore_case(key, "toggle_hotkey") && parse_hotkey(value, &hotkey)) {
        config->toggle_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "lock_source_hotkey") && parse_hotkey(value, &hotkey)) {
        config->lock_source_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "exit_hotkey") && parse_hotkey(value, &hotkey)) {
        config->exit_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "zoom_out_hotkey") && parse_hotkey(value, &hotkey)) {
        config->zoom_out_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "zoom_in_hotkey") && parse_hotkey(value, &hotkey)) {
        config->zoom_in_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "window_shrink_hotkey") && parse_hotkey(value, &hotkey)) {
        config->window_shrink_hotkey = hotkey;
    } else if (ascii_equal_ignore_case(key, "window_grow_hotkey") && parse_hotkey(value, &hotkey)) {
        config->window_grow_hotkey = hotkey;
    }
}

static int load_from_stream(FILE *fp, AppConfig *config) {
    char line[512];
    int first_line = 1;

    config_set_defaults(config);

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *cursor = line;
        char *equals = NULL;
        char *key = NULL;
        char *value = NULL;

        if (first_line &&
            (unsigned char)cursor[0] == 0xEF &&
            (unsigned char)cursor[1] == 0xBB &&
            (unsigned char)cursor[2] == 0xBF) {
            cursor += 3;
        }
        first_line = 0;

        cursor[strcspn(cursor, "\r\n")] = '\0';
        remove_inline_comment(cursor);
        cursor = trim_ascii(cursor);
        if (*cursor == '\0') {
            continue;
        }

        equals = strchr(cursor, '=');
        if (equals == NULL) {
            continue;
        }

        *equals = '\0';
        key = trim_ascii(cursor);
        value = trim_ascii(equals + 1);
        if (*key == '\0' || *value == '\0') {
            continue;
        }

        apply_config_entry(config, key, value);
    }

    return 1;
}

int config_load_file(const char *path, AppConfig *config) {
    FILE *fp = NULL;
    int result = 0;
    if (config == NULL) {
        return 0;
    }
    config_set_defaults(config);
    if (path == NULL) {
        return 0;
    }

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }

    result = load_from_stream(fp, config);
    fclose(fp);
    return result;
}

int config_load_wide_file(const wchar_t *path, AppConfig *config) {
    FILE *fp = NULL;
    int result = 0;
    if (config == NULL) {
        return 0;
    }
    config_set_defaults(config);
    if (path == NULL) {
        return 0;
    }

    fp = _wfopen(path, L"rb");
    if (fp == NULL) {
        return 0;
    }

    result = load_from_stream(fp, config);
    fclose(fp);
    return result;
}

static int write_default_to_stream(FILE *fp, const AppConfig *config) {
    if (fp == NULL || config == NULL) {
        return 0;
    }

    fprintf(fp,
            "; 屏幕放大器配置文件\n"
            "; 编码建议：UTF-8 without BOM\n"
            "; 修改后请重启放大器生效\n"
            "; 无标题栏窗口移动方式：按住 Alt，再拖动放大窗口内部\n"
            "; 调整大小方式：拖动放大窗口四角或边缘\n"
            "; 窗口外观：四周保留金黄色圆角框，方便一眼看出这是放大窗口\n"
            "\n"
            "; 初始放大倍率\n"
            "zoom=%.2f\n"
            "\n"
            "; 刷新帧率，建议 20 到 30\n"
            "fps=%d\n"
            "\n"
            "; 初始放大窗口宽度\n"
            "window_width=%d\n"
            "\n"
            "; 初始放大窗口高度\n"
            "window_height=%d\n"
            "\n"
            "; 是否启用点击/滚轮映射\n"
            "click_mapping=%s\n"
            "\n"
            "; 退出程序\n"
            "exit_hotkey=Ctrl+Alt+Q\n"
            "\n"
            "; 显示 / 隐藏放大器\n"
            "toggle_hotkey=Ctrl+Alt+W\n"
            "\n"
            "; 锁定 / 取消锁定当前源区域\n"
            "lock_source_hotkey=Ctrl+Alt+E\n"
            "\n"
            "; 减小放大倍率\n"
            "zoom_out_hotkey=Ctrl+Alt+A\n"
            "\n"
            "; 增大放大倍率\n"
            "zoom_in_hotkey=Ctrl+Alt+S\n"
            "\n"
            "; 缩小放大窗口\n"
            "window_shrink_hotkey=Ctrl+Alt+D\n"
            "\n"
            "; 放大放大窗口\n"
            "window_grow_hotkey=Ctrl+Alt+F\n",
            config->zoom,
            config->fps,
            config->window_width,
            config->window_height,
            config->click_mapping ? "true" : "false");

    return ferror(fp) == 0;
}

int config_write_default_file(const char *path, const AppConfig *config) {
    FILE *fp = NULL;
    int result;

    if (path == NULL || config == NULL) {
        return 0;
    }

    fp = fopen(path, "wb");
    if (fp == NULL) {
        return 0;
    }

    result = write_default_to_stream(fp, config);
    fclose(fp);
    return result;
}

int config_write_default_wide_file(const wchar_t *path, const AppConfig *config) {
    FILE *fp = NULL;
    int result;

    if (path == NULL || config == NULL) {
        return 0;
    }

    fp = _wfopen(path, L"wb");
    if (fp == NULL) {
        return 0;
    }

    result = write_default_to_stream(fp, config);
    fclose(fp);
    return result;
}
