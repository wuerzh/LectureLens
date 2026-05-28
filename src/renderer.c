#include "renderer.h"

#include <magnification.h>
#include <stdio.h>
#include <string.h>

#include "magnifier_math.h"

#ifndef WC_MAGNIFIER
#define WC_MAGNIFIER L"Magnifier"
#endif

#ifndef MS_SHOWMAGNIFIEDCURSOR
#define MS_SHOWMAGNIFIEDCURSOR 0x0001L
#endif

typedef BOOL (WINAPI *MagInitializeFunc)(void);
typedef BOOL (WINAPI *MagSetWindowSourceFunc)(HWND hwnd, RECT rect);
typedef BOOL (WINAPI *MagSetWindowTransformFunc)(HWND hwnd, PMAGTRANSFORM transform);
typedef BOOL (WINAPI *MagSetWindowFilterListFunc)(HWND hwnd, DWORD mode, int count, HWND *windows);
typedef BOOL (WINAPI *MagUninitializeFunc)(void);

static int rect_width(RECT rect) {
    return rect.right - rect.left;
}

static int rect_height(RECT rect) {
    return rect.bottom - rect.top;
}

static void renderer_fallback_clear(HWND hwnd, HDC hdc, RECT client_rect) {
    HBRUSH brush = CreateSolidBrush(RGB(32, 32, 32));
    FillRect(hdc, &client_rect, brush);
    DeleteObject(brush);
    SetTextColor(hdc, RGB(255, 255, 255));
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, L"无法捕获屏幕", -1, &client_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    (void)hwnd;
}

static void renderer_draw_frame(HWND hwnd, HDC hdc, RECT client_rect) {
    HPEN pen;
    HGDIOBJ old_pen;
    HGDIOBJ old_brush;
    RECT outline = client_rect;

    (void)hwnd;
    InflateRect(&outline, -1, -1);
    pen = CreatePen(PS_SOLID, MAG_FRAME_STROKE, mag_frame_color());
    old_pen = SelectObject(hdc, pen);
    old_brush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(
        hdc,
        outline.left,
        outline.top,
        outline.right,
        outline.bottom,
        MAG_FRAME_RADIUS,
        MAG_FRAME_RADIUS);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

static void renderer_fill_frame_background(HDC hdc, RECT client_rect) {
    HBRUSH brush = CreateSolidBrush(RGB(18, 18, 18));
    FillRect(hdc, &client_rect, brush);
    DeleteObject(brush);
}

static int load_proc(HMODULE module, const char *name, void *target, size_t target_size) {
    FARPROC proc = GetProcAddress(module, name);
    if (proc == NULL) {
        return 0;
    }
    memcpy(target, &proc, target_size);
    return 1;
}

int renderer_init(MagnifierRenderer *renderer, HWND parent_hwnd, HINSTANCE instance) {
    MagInitializeFunc mag_initialize = NULL;
    RECT client_rect;

    if (renderer == NULL) {
        return 0;
    }
    memset(renderer, 0, sizeof(*renderer));
    renderer->parent_hwnd = parent_hwnd;
    SetRectEmpty(&renderer->source_rect);

    renderer->mag_module = LoadLibraryW(L"Magnification.dll");
    if (renderer->mag_module != NULL) {
        load_proc(renderer->mag_module, "MagInitialize", &mag_initialize, sizeof(mag_initialize));
        load_proc(renderer->mag_module, "MagSetWindowSource",
                  &renderer->MagSetWindowSourcePtr, sizeof(renderer->MagSetWindowSourcePtr));
        load_proc(renderer->mag_module, "MagSetWindowTransform",
                  &renderer->MagSetWindowTransformPtr, sizeof(renderer->MagSetWindowTransformPtr));
        load_proc(renderer->mag_module, "MagSetWindowFilterList",
                  &renderer->MagSetWindowFilterListPtr, sizeof(renderer->MagSetWindowFilterListPtr));
        load_proc(renderer->mag_module, "MagUninitialize",
                  &renderer->MagUninitializePtr, sizeof(renderer->MagUninitializePtr));

        if (mag_initialize != NULL &&
            renderer->MagSetWindowSourcePtr != NULL &&
            renderer->MagSetWindowTransformPtr != NULL &&
            renderer->MagUninitializePtr != NULL &&
            mag_initialize()) {
            renderer->mag_initialized = 1;
            GetClientRect(parent_hwnd, &client_rect);
            renderer->mag_hwnd = CreateWindowExW(
                0,
                WC_MAGNIFIER,
                L"Magnifier",
                WS_CHILD | WS_VISIBLE | WS_DISABLED | MS_SHOWMAGNIFIEDCURSOR,
                0,
                0,
                rect_width(client_rect),
                rect_height(client_rect),
                parent_hwnd,
                NULL,
                instance,
                NULL);

            if (renderer->mag_hwnd != NULL) {
                if (renderer->MagSetWindowFilterListPtr != NULL) {
                    HWND exclude[] = {parent_hwnd};
                    renderer->MagSetWindowFilterListPtr(renderer->mag_hwnd, MW_FILTERMODE_EXCLUDE, 1, exclude);
                }
                renderer->using_magnification_api = 1;
                return 1;
            }
        }
    }

    renderer->using_magnification_api = 0;
    return 1;
}

void renderer_resize(MagnifierRenderer *renderer) {
    RECT client_rect;
    RECT content_rect;
    if (renderer == NULL || renderer->parent_hwnd == NULL) {
        return;
    }
    if (renderer->using_magnification_api && renderer->mag_hwnd != NULL) {
        GetClientRect(renderer->parent_hwnd, &client_rect);
        content_rect = mag_content_rect(client_rect);
        MoveWindow(
            renderer->mag_hwnd,
            content_rect.left,
            content_rect.top,
            rect_width(content_rect),
            rect_height(content_rect),
            TRUE);
    }
}

void renderer_update(MagnifierRenderer *renderer, RECT source_rect, double zoom) {
    if (renderer == NULL) {
        return;
    }

    renderer->source_rect = source_rect;
    if (renderer->using_magnification_api && renderer->mag_hwnd != NULL) {
        MAGTRANSFORM transform;
        memset(&transform, 0, sizeof(transform));
        transform.v[0][0] = (float)zoom;
        transform.v[1][1] = (float)zoom;
        transform.v[2][2] = 1.0f;
        renderer->MagSetWindowTransformPtr(renderer->mag_hwnd, &transform);
        renderer->MagSetWindowSourcePtr(renderer->mag_hwnd, source_rect);
        InvalidateRect(renderer->mag_hwnd, NULL, TRUE);
    } else if (renderer->parent_hwnd != NULL) {
        InvalidateRect(renderer->parent_hwnd, NULL, FALSE);
    }
}

void renderer_paint(MagnifierRenderer *renderer) {
    PAINTSTRUCT paint;
    HDC window_dc;
    HDC screen_dc;
    RECT client_rect;
    RECT content_rect;
    int client_width;
    int client_height;
    int source_width;
    int source_height;

    if (renderer == NULL || renderer->parent_hwnd == NULL) {
        return;
    }

    window_dc = BeginPaint(renderer->parent_hwnd, &paint);
    GetClientRect(renderer->parent_hwnd, &client_rect);
    content_rect = mag_content_rect(client_rect);
    client_width = rect_width(content_rect);
    client_height = rect_height(content_rect);
    source_width = rect_width(renderer->source_rect);
    source_height = rect_height(renderer->source_rect);

    if (renderer->using_magnification_api) {
        renderer_fill_frame_background(window_dc, client_rect);
        renderer_draw_frame(renderer->parent_hwnd, window_dc, client_rect);
        EndPaint(renderer->parent_hwnd, &paint);
        return;
    }

    renderer_fill_frame_background(window_dc, client_rect);
    if (client_width < 1 || client_height < 1 || source_width < 1 || source_height < 1) {
        renderer_fallback_clear(renderer->parent_hwnd, window_dc, client_rect);
        renderer_draw_frame(renderer->parent_hwnd, window_dc, client_rect);
        EndPaint(renderer->parent_hwnd, &paint);
        return;
    }

    screen_dc = GetDC(NULL);
    if (screen_dc == NULL) {
        renderer_fallback_clear(renderer->parent_hwnd, window_dc, client_rect);
        renderer_draw_frame(renderer->parent_hwnd, window_dc, client_rect);
        EndPaint(renderer->parent_hwnd, &paint);
        return;
    }

    SetStretchBltMode(window_dc, HALFTONE);
    SetBrushOrgEx(window_dc, 0, 0, NULL);
    if (!StretchBlt(
            window_dc,
            content_rect.left,
            content_rect.top,
            client_width,
            client_height,
            screen_dc,
            renderer->source_rect.left,
            renderer->source_rect.top,
            source_width,
            source_height,
            SRCCOPY)) {
        renderer_fallback_clear(renderer->parent_hwnd, window_dc, client_rect);
    }

    renderer_draw_frame(renderer->parent_hwnd, window_dc, client_rect);

    ReleaseDC(NULL, screen_dc);
    EndPaint(renderer->parent_hwnd, &paint);
}

void renderer_destroy(MagnifierRenderer *renderer) {
    if (renderer == NULL) {
        return;
    }

    if (renderer->mag_hwnd != NULL) {
        DestroyWindow(renderer->mag_hwnd);
        renderer->mag_hwnd = NULL;
    }
    if (renderer->mag_initialized && renderer->MagUninitializePtr != NULL) {
        renderer->MagUninitializePtr();
        renderer->mag_initialized = 0;
    }
    if (renderer->mag_module != NULL) {
        FreeLibrary(renderer->mag_module);
        renderer->mag_module = NULL;
    }
}
