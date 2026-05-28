#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app_config.h"
#include "magnifier_math.h"
#include "window_hit_test.h"

static int failures = 0;

#define CHECK_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

#define CHECK_INT(actual, expected) do { \
    int a__ = (int)(actual); \
    int e__ = (int)(expected); \
    if (a__ != e__) { \
        fprintf(stderr, "FAIL %s:%d: expected %s=%d, got %d\n", \
                __FILE__, __LINE__, #actual, e__, a__); \
        failures++; \
    } \
} while (0)

#define CHECK_DOUBLE(actual, expected) do { \
    double a__ = (double)(actual); \
    double e__ = (double)(expected); \
    if (fabs(a__ - e__) > 0.0001) { \
        fprintf(stderr, "FAIL %s:%d: expected %s=%.4f, got %.4f\n", \
                __FILE__, __LINE__, #actual, e__, a__); \
        failures++; \
    } \
} while (0)

static void test_defaults_use_left_hand_hotkeys(void) {
    AppConfig cfg;
    config_set_defaults(&cfg);

    CHECK_DOUBLE(cfg.zoom, 2.0);
    CHECK_INT(cfg.fps, 30);
    CHECK_INT(cfg.window_width, 520);
    CHECK_INT(cfg.window_height, 320);
    CHECK_INT(cfg.click_mapping, 1);

    CHECK_INT(cfg.exit_hotkey.modifiers, MOD_CONTROL | MOD_ALT);
    CHECK_INT(cfg.exit_hotkey.vk, 'Q');
    CHECK_INT(cfg.toggle_hotkey.vk, 'W');
    CHECK_INT(cfg.lock_source_hotkey.vk, 'E');
    CHECK_INT(cfg.zoom_out_hotkey.vk, 'A');
    CHECK_INT(cfg.zoom_in_hotkey.vk, 'S');
    CHECK_INT(cfg.window_shrink_hotkey.vk, 'D');
    CHECK_INT(cfg.window_grow_hotkey.vk, 'F');
}

static void test_parse_hotkey_accepts_spaces_case_and_names(void) {
    Hotkey hotkey;

    CHECK_TRUE(parse_hotkey(" ctrl + alt + q ", &hotkey));
    CHECK_INT(hotkey.modifiers, MOD_CONTROL | MOD_ALT);
    CHECK_INT(hotkey.vk, 'Q');

    CHECK_TRUE(parse_hotkey("Shift+Win+F12", &hotkey));
    CHECK_INT(hotkey.modifiers, MOD_SHIFT | MOD_WIN);
    CHECK_INT(hotkey.vk, VK_F12);

    CHECK_TRUE(parse_hotkey("Ctrl+Alt+Plus", &hotkey));
    CHECK_INT(hotkey.vk, VK_OEM_PLUS);

    CHECK_TRUE(parse_hotkey("Ctrl+Alt+Minus", &hotkey));
    CHECK_INT(hotkey.vk, VK_OEM_MINUS);

    CHECK_TRUE(!parse_hotkey("Ctrl+Alt+NotAKey", &hotkey));
}

static void test_config_load_ignores_utf8_chinese_comments(void) {
    const char *path = "tests\\tmp_config.ini";
    FILE *fp = fopen(path, "wb");
    CHECK_TRUE(fp != NULL);
    if (fp == NULL) {
        return;
    }

    fputs("; 初始放大倍率\n", fp);
    fputs("zoom=3.5\n", fp);
    fputs("# 中文注释会被忽略\n", fp);
    fputs("window_width=640\n", fp);
    fputs("window_height=360\n", fp);
    fputs("click_mapping=false\n", fp);
    fputs("toggle_hotkey=Ctrl+Alt+F\n", fp);
    fputs("unknown_key=ignored\n", fp);
    fclose(fp);

    AppConfig cfg;
    CHECK_TRUE(config_load_file(path, &cfg));

    CHECK_DOUBLE(cfg.zoom, 3.5);
    CHECK_INT(cfg.window_width, 640);
    CHECK_INT(cfg.window_height, 360);
    CHECK_INT(cfg.click_mapping, 0);
    CHECK_INT(cfg.toggle_hotkey.vk, 'F');
    CHECK_INT(cfg.exit_hotkey.vk, 'Q');

    remove(path);
}

static void test_config_writes_default_file_when_missing(void) {
    const char *path = "tests\\tmp_generated_config.ini";
    AppConfig cfg;
    FILE *fp;
    long size;
    char *content;

    remove(path);
    config_set_defaults(&cfg);
    CHECK_TRUE(config_write_default_file(path, &cfg));

    fp = fopen(path, "rb");
    CHECK_TRUE(fp != NULL);
    if (fp == NULL) {
        return;
    }

    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    content = (char *)calloc((size_t)size + 1, 1);
    CHECK_TRUE(content != NULL);
    if (content != NULL) {
        CHECK_TRUE(fread(content, 1, (size_t)size, fp) == (size_t)size);
    }
    fclose(fp);

    CHECK_TRUE(size > 200);
    if (content != NULL) {
        CHECK_TRUE(strstr(content, "按住 Alt") != NULL);
        CHECK_TRUE(strstr(content, "拖动放大窗口") != NULL);
        CHECK_TRUE(strstr(content, "金黄色圆角框") != NULL);
        CHECK_TRUE(strstr(content, "\xE9\x97\xAA\xE7\x83\x81") == NULL);
        CHECK_TRUE(strstr(content, "mode_hotkey") == NULL);
        CHECK_TRUE(strstr(content, "Ctrl+Alt+R") == NULL);
        free(content);
    }
    CHECK_TRUE(config_load_file(path, &cfg));
    CHECK_INT(cfg.exit_hotkey.vk, 'Q');
    CHECK_INT(cfg.toggle_hotkey.vk, 'W');
    CHECK_INT(cfg.lock_source_hotkey.vk, 'E');
    CHECK_INT(cfg.window_grow_hotkey.vk, 'F');

    remove(path);
}

static void test_source_rect_uses_window_size_divided_by_zoom(void) {
    RECT bounds = {0, 0, 1920, 1080};
    POINT center = {1000, 500};

    RECT source = mag_compute_source_rect(center, 520, 320, 2.0, bounds);

    CHECK_INT(source.left, 870);
    CHECK_INT(source.top, 420);
    CHECK_INT(source.right, 1130);
    CHECK_INT(source.bottom, 580);
}

static void test_source_rect_clamps_to_screen_bounds(void) {
    RECT bounds = {0, 0, 1920, 1080};
    POINT center = {10, 10};

    RECT source = mag_compute_source_rect(center, 520, 320, 2.0, bounds);

    CHECK_INT(source.left, 0);
    CHECK_INT(source.top, 0);
    CHECK_INT(source.right, 260);
    CHECK_INT(source.bottom, 160);
}

static void test_client_point_maps_back_to_original_screen_point(void) {
    RECT source = {870, 420, 1130, 580};
    POINT client = {260, 160};

    POINT screen = mag_map_client_to_source(client, 520, 320, source);

    CHECK_INT(screen.x, 1000);
    CHECK_INT(screen.y, 500);
}

static void test_client_point_mapping_never_exceeds_source_rect(void) {
    RECT source = {870, 420, 1130, 580};
    POINT client = {519, 319};

    POINT screen = mag_map_client_to_source(client, 520, 320, source);

    CHECK_INT(screen.x, 1129);
    CHECK_INT(screen.y, 579);
}

static void test_frame_content_rect_leaves_visible_rounded_border(void) {
    RECT client = {0, 0, 520, 320};
    RECT content = mag_content_rect(client);

    CHECK_INT(content.left, 4);
    CHECK_INT(content.top, 4);
    CHECK_INT(content.right, 516);
    CHECK_INT(content.bottom, 316);
}

static void test_framed_client_mapping_ignores_border_area(void) {
    RECT content = {4, 4, 516, 316};
    RECT source = {870, 420, 1130, 580};
    POINT client = {260, 160};

    POINT screen = mag_map_framed_client_to_source(client, content, source);

    CHECK_INT(screen.x, 1000);
    CHECK_INT(screen.y, 500);
}

static void test_frame_color_is_fixed_gold(void) {
    CHECK_INT(mag_frame_color(), RGB(255, 210, 64));
}

static void test_window_hit_test_uses_large_resize_corners(void) {
    RECT window = {100, 100, 620, 420};

    CHECK_INT(mag_window_hit_test(window, (POINT){105, 105}, 22, 0), HTTOPLEFT);
    CHECK_INT(mag_window_hit_test(window, (POINT){615, 105}, 22, 0), HTTOPRIGHT);
    CHECK_INT(mag_window_hit_test(window, (POINT){105, 415}, 22, 0), HTBOTTOMLEFT);
    CHECK_INT(mag_window_hit_test(window, (POINT){615, 415}, 22, 0), HTBOTTOMRIGHT);
}

static void test_window_hit_test_keeps_center_clickable_unless_alt_is_down(void) {
    RECT window = {100, 100, 620, 420};
    POINT center = {360, 260};

    CHECK_INT(mag_window_hit_test(window, center, 22, 0), HTCLIENT);
    CHECK_INT(mag_window_hit_test(window, center, 22, 1), HTCAPTION);
}

int main(void) {
    test_defaults_use_left_hand_hotkeys();
    test_parse_hotkey_accepts_spaces_case_and_names();
    test_config_load_ignores_utf8_chinese_comments();
    test_config_writes_default_file_when_missing();
    test_source_rect_uses_window_size_divided_by_zoom();
    test_source_rect_clamps_to_screen_bounds();
    test_client_point_maps_back_to_original_screen_point();
    test_client_point_mapping_never_exceeds_source_rect();
    test_frame_content_rect_leaves_visible_rounded_border();
    test_framed_client_mapping_ignores_border_area();
    test_frame_color_is_fixed_gold();
    test_window_hit_test_uses_large_resize_corners();
    test_window_hit_test_keeps_center_clickable_unless_alt_is_down();

    if (failures != 0) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }

    puts("All core tests passed.");
    return 0;
}
