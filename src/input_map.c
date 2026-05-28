#include "input_map.h"

static void send_mouse_flags(DWORD flags, DWORD data) {
    INPUT input;
    ZeroMemory(&input, sizeof(input));
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = flags;
    input.mi.mouseData = data;
    SendInput(1, &input, sizeof(input));
}

static void with_hidden_lens(HWND lens_hwnd, POINT target, void (*action)(void *), void *context) {
    BOOL was_visible = IsWindowVisible(lens_hwnd);
    if (was_visible) {
        ShowWindow(lens_hwnd, SW_HIDE);
        Sleep(25);
    }

    SetCursorPos(target.x, target.y);
    action(context);

    if (was_visible) {
        Sleep(25);
        ShowWindow(lens_hwnd, SW_SHOWNOACTIVATE);
    }
}

static void left_click_action(void *context) {
    int double_click = *(int *)context;
    int count = double_click ? 2 : 1;
    int index;
    for (index = 0; index < count; index++) {
        send_mouse_flags(MOUSEEVENTF_LEFTDOWN, 0);
        send_mouse_flags(MOUSEEVENTF_LEFTUP, 0);
        if (double_click && index == 0) {
            Sleep(60);
        }
    }
}

static void right_click_action(void *context) {
    (void)context;
    send_mouse_flags(MOUSEEVENTF_RIGHTDOWN, 0);
    send_mouse_flags(MOUSEEVENTF_RIGHTUP, 0);
}

static void wheel_action(void *context) {
    int delta = *(int *)context;
    send_mouse_flags(MOUSEEVENTF_WHEEL, (DWORD)delta);
}

void input_forward_left_click(HWND lens_hwnd, POINT target, int double_click) {
    with_hidden_lens(lens_hwnd, target, left_click_action, &double_click);
}

void input_forward_right_click(HWND lens_hwnd, POINT target) {
    with_hidden_lens(lens_hwnd, target, right_click_action, NULL);
}

void input_forward_wheel(HWND lens_hwnd, POINT target, int wheel_delta) {
    with_hidden_lens(lens_hwnd, target, wheel_action, &wheel_delta);
}
