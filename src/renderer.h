#ifndef RENDERER_H
#define RENDERER_H

#include <windows.h>

typedef struct MagnifierRenderer {
    int using_magnification_api;
    int mag_initialized;
    HWND parent_hwnd;
    HWND mag_hwnd;
    HMODULE mag_module;
    BOOL (WINAPI *MagSetWindowSourcePtr)(HWND hwnd, RECT rect);
    BOOL (WINAPI *MagSetWindowTransformPtr)(HWND hwnd, void *transform);
    BOOL (WINAPI *MagSetWindowFilterListPtr)(HWND hwnd, DWORD mode, int count, HWND *windows);
    BOOL (WINAPI *MagUninitializePtr)(void);
    RECT source_rect;
} MagnifierRenderer;

int renderer_init(MagnifierRenderer *renderer, HWND parent_hwnd, HINSTANCE instance);
void renderer_resize(MagnifierRenderer *renderer);
void renderer_update(MagnifierRenderer *renderer, RECT source_rect, double zoom);
void renderer_paint(MagnifierRenderer *renderer);
void renderer_destroy(MagnifierRenderer *renderer);

#endif
