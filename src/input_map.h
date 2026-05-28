#ifndef INPUT_MAP_H
#define INPUT_MAP_H

#include <windows.h>

void input_forward_left_click(HWND lens_hwnd, POINT target, int double_click);
void input_forward_right_click(HWND lens_hwnd, POINT target);
void input_forward_wheel(HWND lens_hwnd, POINT target, int wheel_delta);

#endif
