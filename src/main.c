#define WIN32_LEAN_AND_MEAN

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <windowsx.h>
#include <wchar.h>

#include "app_config.h"
#include "input_map.h"
#include "magnifier_math.h"
#include "renderer.h"
#include "window_hit_test.h"

#define APP_CLASS_NAME L"LectureLens"
#define TIMER_REFRESH 1
#define HOTKEY_TOGGLE 101
#define HOTKEY_LOCK_SOURCE 103
#define HOTKEY_EXIT 104
#define HOTKEY_ZOOM_OUT 105
#define HOTKEY_ZOOM_IN 106
#define HOTKEY_WINDOW_SHRINK 107
#define HOTKEY_WINDOW_GROW 108

typedef struct AppState {
    HINSTANCE instance;
    HWND hwnd;
    AppConfig config;
    MagnifierRenderer renderer;
    double zoom;
    int locked_mode;
    POINT locked_center;
    POINT last_follow_center;
    RECT current_source;
    int hotkey_failures;
} AppState;

typedef BOOL (WINAPI *SetProcessDpiAwarenessContextFunc)(HANDLE value);

static void enable_dpi_awareness(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    SetProcessDpiAwarenessContextFunc set_context = NULL;

    if (user32 != NULL) {
        FARPROC proc = GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        memcpy(&set_context, &proc, sizeof(set_context));
    }
    if (set_context != NULL && set_context((HANDLE)-4)) {
        return;
    }

    SetProcessDPIAware();
}

static RECT get_virtual_screen_bounds(void) {
    RECT bounds;
    bounds.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    bounds.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    bounds.right = bounds.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    bounds.bottom = bounds.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (bounds.right <= bounds.left || bounds.bottom <= bounds.top) {
        bounds.left = 0;
        bounds.top = 0;
        bounds.right = GetSystemMetrics(SM_CXSCREEN);
        bounds.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    return bounds;
}

static int rect_width(RECT rect) {
    return rect.right - rect.left;
}

static int rect_height(RECT rect) {
    return rect.bottom - rect.top;
}

static AppState *get_state(HWND hwnd) {
    return (AppState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
}

static void get_config_path(wchar_t *path, DWORD capacity) {
    DWORD length;
    wchar_t *slash;

    if (capacity == 0) {
        return;
    }
    path[0] = L'\0';
    length = GetModuleFileNameW(NULL, path, capacity);
    if (length == 0 || length >= capacity) {
        return;
    }

    slash = wcsrchr(path, L'\\');
    if (slash == NULL) {
        slash = path;
    } else {
        slash++;
    }
    wcscpy_s(slash, capacity - (DWORD)(slash - path), L"config.ini");
}

static int register_one_hotkey(HWND hwnd, int id, Hotkey hotkey) {
    UINT modifiers = hotkey.modifiers | MOD_NOREPEAT;
    if (hotkey.vk == 0) {
        return 0;
    }
    return RegisterHotKey(hwnd, id, modifiers, hotkey.vk) != 0;
}

static void register_hotkeys(AppState *state) {
    if (!register_one_hotkey(state->hwnd, HOTKEY_TOGGLE, state->config.toggle_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_LOCK_SOURCE, state->config.lock_source_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_EXIT, state->config.exit_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_ZOOM_OUT, state->config.zoom_out_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_ZOOM_IN, state->config.zoom_in_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_WINDOW_SHRINK, state->config.window_shrink_hotkey)) {
        state->hotkey_failures++;
    }
    if (!register_one_hotkey(state->hwnd, HOTKEY_WINDOW_GROW, state->config.window_grow_hotkey)) {
        state->hotkey_failures++;
    }
}

static void unregister_hotkeys(HWND hwnd) {
    UnregisterHotKey(hwnd, HOTKEY_TOGGLE);
    UnregisterHotKey(hwnd, HOTKEY_LOCK_SOURCE);
    UnregisterHotKey(hwnd, HOTKEY_EXIT);
    UnregisterHotKey(hwnd, HOTKEY_ZOOM_OUT);
    UnregisterHotKey(hwnd, HOTKEY_ZOOM_IN);
    UnregisterHotKey(hwnd, HOTKEY_WINDOW_SHRINK);
    UnregisterHotKey(hwnd, HOTKEY_WINDOW_GROW);
}

static void update_title(AppState *state) {
    wchar_t title[128];
    const wchar_t *mode = state->locked_mode ? L"固定源区域" : L"跟随鼠标";
    const wchar_t *backend = state->renderer.using_magnification_api ? L"MagAPI" : L"GDI";
    swprintf_s(title, sizeof(title) / sizeof(title[0]), L"LectureLens - %s - %.2fx - %s", mode, state->zoom, backend);
    SetWindowTextW(state->hwnd, title);
}

static void apply_rounded_window_region(HWND hwnd) {
    RECT client_rect;
    HRGN region;
    int width;
    int height;

    if (hwnd == NULL || !GetClientRect(hwnd, &client_rect)) {
        return;
    }

    width = rect_width(client_rect);
    height = rect_height(client_rect);
    if (width < 1 || height < 1) {
        return;
    }

    region = CreateRoundRectRgn(0, 0, width + 1, height + 1, MAG_FRAME_RADIUS, MAG_FRAME_RADIUS);
    if (region != NULL && !SetWindowRgn(hwnd, region, TRUE)) {
        DeleteObject(region);
    }
}

static POINT current_cursor_point(void) {
    POINT point = {0, 0};
    GetCursorPos(&point);
    return point;
}

static int cursor_is_over_lens(HWND hwnd, POINT cursor) {
    RECT window_rect;
    if (!GetWindowRect(hwnd, &window_rect)) {
        return 0;
    }
    return PtInRect(&window_rect, cursor);
}

static POINT choose_source_center(AppState *state) {
    POINT cursor;
    if (state->locked_mode) {
        return state->locked_center;
    }

    cursor = current_cursor_point();
    if (!cursor_is_over_lens(state->hwnd, cursor)) {
        state->last_follow_center = cursor;
    }
    return state->last_follow_center;
}

static void update_source(AppState *state) {
    RECT client_rect;
    RECT content_rect;
    RECT bounds;
    POINT center;
    int content_width;
    int content_height;

    if (state == NULL || state->hwnd == NULL || !IsWindowVisible(state->hwnd)) {
        return;
    }

    GetClientRect(state->hwnd, &client_rect);
    content_rect = mag_content_rect(client_rect);
    content_width = rect_width(content_rect);
    content_height = rect_height(content_rect);
    if (content_width < 1 || content_height < 1) {
        return;
    }

    bounds = get_virtual_screen_bounds();
    center = choose_source_center(state);
    state->current_source = mag_compute_source_rect(center, content_width, content_height, state->zoom, bounds);
    renderer_update(&state->renderer, state->current_source, state->zoom);
}

static void toggle_visible(AppState *state) {
    if (IsWindowVisible(state->hwnd)) {
        ShowWindow(state->hwnd, SW_HIDE);
    } else {
        ShowWindow(state->hwnd, SW_SHOWNOACTIVATE);
        SetWindowPos(state->hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        update_source(state);
    }
}

static void set_locked_mode(AppState *state, int locked) {
    state->locked_mode = locked;
    if (locked) {
        state->locked_center = current_cursor_point();
    }
    update_title(state);
    update_source(state);
}

static POINT map_client_lparam_to_source(AppState *state, LPARAM lparam) {
    RECT client_rect;
    RECT content_rect;
    POINT client;

    GetClientRect(state->hwnd, &client_rect);
    content_rect = mag_content_rect(client_rect);
    client.x = GET_X_LPARAM(lparam);
    client.y = GET_Y_LPARAM(lparam);
    return mag_map_framed_client_to_source(client, content_rect, state->current_source);
}

static void forward_left_click(AppState *state, LPARAM lparam) {
    POINT target;
    if (!state->config.click_mapping) {
        return;
    }
    target = map_client_lparam_to_source(state, lparam);
    input_forward_left_click(state->hwnd, target, 0);
}

static void forward_right_click(AppState *state, LPARAM lparam) {
    POINT target;
    if (!state->config.click_mapping) {
        return;
    }
    target = map_client_lparam_to_source(state, lparam);
    input_forward_right_click(state->hwnd, target);
}

static void forward_wheel(AppState *state, WPARAM wparam, LPARAM lparam) {
    RECT client_rect;
    POINT client;
    POINT target;
    int delta;

    if (!state->config.click_mapping) {
        return;
    }

    GetClientRect(state->hwnd, &client_rect);
    client_rect = mag_content_rect(client_rect);
    client.x = GET_X_LPARAM(lparam);
    client.y = GET_Y_LPARAM(lparam);
    ScreenToClient(state->hwnd, &client);
    target = mag_map_framed_client_to_source(client, client_rect, state->current_source);
    delta = GET_WHEEL_DELTA_WPARAM(wparam);
    input_forward_wheel(state->hwnd, target, delta);
}

static void handle_hotkey(AppState *state, WPARAM id) {
    switch ((int)id) {
    case HOTKEY_TOGGLE:
        toggle_visible(state);
        break;
    case HOTKEY_LOCK_SOURCE:
        set_locked_mode(state, !state->locked_mode);
        break;
    case HOTKEY_EXIT:
        DestroyWindow(state->hwnd);
        break;
    case HOTKEY_ZOOM_OUT:
        state->zoom = mag_adjust_zoom(state->zoom, -1);
        update_title(state);
        update_source(state);
        break;
    case HOTKEY_ZOOM_IN:
        state->zoom = mag_adjust_zoom(state->zoom, 1);
        update_title(state);
        update_source(state);
        break;
    case HOTKEY_WINDOW_SHRINK:
        mag_adjust_window_size(state->hwnd, -1);
        update_source(state);
        break;
    case HOTKEY_WINDOW_GROW:
        mag_adjust_window_size(state->hwnd, 1);
        update_source(state);
        break;
    default:
        break;
    }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    AppState *state = get_state(hwnd);

    switch (message) {
    case WM_NCCREATE: {
        CREATESTRUCTW *create = (CREATESTRUCTW *)lparam;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
        return TRUE;
    }
    case WM_CREATE:
        state = get_state(hwnd);
        state->hwnd = hwnd;
        state->last_follow_center = current_cursor_point();
        state->locked_center = state->last_follow_center;
        renderer_init(&state->renderer, hwnd, state->instance);
        renderer_resize(&state->renderer);
        apply_rounded_window_region(hwnd);
        register_hotkeys(state);
        update_title(state);
        SetTimer(hwnd, TIMER_REFRESH, (UINT)(1000 / state->config.fps), NULL);
        update_source(state);
        if (state->hotkey_failures > 0) {
            MessageBoxW(hwnd,
                        L"部分全局快捷键注册失败，可能和其他软件冲突。可以修改 config.ini 后重启。",
                        L"LectureLens",
                        MB_OK | MB_ICONWARNING);
        }
        return 0;
    case WM_TIMER:
        if (wparam == TIMER_REFRESH) {
            update_source(state);
            return 0;
        }
        break;
    case WM_HOTKEY:
        handle_hotkey(state, wparam);
        return 0;
    case WM_SIZE:
        apply_rounded_window_region(hwnd);
        renderer_resize(&state->renderer);
        update_source(state);
        return 0;
    case WM_NCHITTEST: {
        RECT window_rect;
        POINT point;
        int alt_down;
        GetWindowRect(hwnd, &window_rect);
        point.x = GET_X_LPARAM(lparam);
        point.y = GET_Y_LPARAM(lparam);
        alt_down = (GetKeyState(VK_MENU) & 0x8000) != 0;
        return mag_window_hit_test(window_rect, point, MAG_RESIZE_HIT_MARGIN, alt_down);
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *info = (MINMAXINFO *)lparam;
        info->ptMinTrackSize.x = MAG_MIN_WINDOW_WIDTH;
        info->ptMinTrackSize.y = MAG_MIN_WINDOW_HEIGHT;
        return 0;
    }
    case WM_LBUTTONUP:
        forward_left_click(state, lparam);
        return 0;
    case WM_LBUTTONDBLCLK:
        return 0;
    case WM_RBUTTONUP:
        forward_right_click(state, lparam);
        return 0;
    case WM_MOUSEWHEEL:
        forward_wheel(state, wparam, lparam);
        return 0;
    case WM_PAINT:
        renderer_paint(&state->renderer);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, TIMER_REFRESH);
        unregister_hotkeys(hwnd);
        renderer_destroy(&state->renderer);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}

static int register_window_class(HINSTANCE instance) {
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = APP_CLASS_NAME;
    return RegisterClassExW(&wc) != 0;
}

static HWND create_main_window(AppState *state) {
    DWORD style = WS_POPUP;
    DWORD ex_style = WS_EX_TOPMOST;
    RECT desired = {0, 0, state->config.window_width, state->config.window_height};
    RECT work_area;
    int window_width;
    int window_height;
    int x;
    int y;

    AdjustWindowRectEx(&desired, style, FALSE, ex_style);
    window_width = rect_width(desired);
    window_height = rect_height(desired);

    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0)) {
        work_area = get_virtual_screen_bounds();
    }

    x = work_area.right - window_width - 40;
    y = work_area.top + 40;
    if (x < work_area.left) {
        x = work_area.left;
    }
    if (y < work_area.top) {
        y = work_area.top;
    }

    return CreateWindowExW(
        ex_style,
        APP_CLASS_NAME,
        L"LectureLens",
        style,
        x,
        y,
        window_width,
        window_height,
        NULL,
        NULL,
        state->instance,
        state);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous_instance, PWSTR command_line, int show_command) {
    AppState state;
    HWND hwnd;
    MSG message;
    wchar_t config_path[MAX_PATH];

    (void)previous_instance;
    (void)command_line;

    enable_dpi_awareness();
    ZeroMemory(&state, sizeof(state));
    state.instance = instance;
    config_set_defaults(&state.config);
    get_config_path(config_path, MAX_PATH);
    if (!config_load_wide_file(config_path, &state.config)) {
        config_write_default_wide_file(config_path, &state.config);
    }
    state.zoom = mag_clamp_zoom(state.config.zoom);

    if (!register_window_class(instance)) {
        MessageBoxW(NULL, L"窗口类注册失败。", L"LectureLens", MB_OK | MB_ICONERROR);
        return 1;
    }

    hwnd = create_main_window(&state);
    if (hwnd == NULL) {
        MessageBoxW(NULL, L"窗口创建失败。", L"LectureLens", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(hwnd, show_command);
    UpdateWindow(hwnd);

    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
