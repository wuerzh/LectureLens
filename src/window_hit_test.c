#include "window_hit_test.h"

static int point_near_left(RECT rect, POINT point, int margin) {
    return point.x >= rect.left && point.x < rect.left + margin;
}

static int point_near_right(RECT rect, POINT point, int margin) {
    return point.x <= rect.right && point.x > rect.right - margin;
}

static int point_near_top(RECT rect, POINT point, int margin) {
    return point.y >= rect.top && point.y < rect.top + margin;
}

static int point_near_bottom(RECT rect, POINT point, int margin) {
    return point.y <= rect.bottom && point.y > rect.bottom - margin;
}

LRESULT mag_window_hit_test(RECT window_rect, POINT screen_point, int resize_margin, int alt_down) {
    int left;
    int right;
    int top;
    int bottom;

    if (resize_margin < 4) {
        resize_margin = 4;
    }

    left = point_near_left(window_rect, screen_point, resize_margin);
    right = point_near_right(window_rect, screen_point, resize_margin);
    top = point_near_top(window_rect, screen_point, resize_margin);
    bottom = point_near_bottom(window_rect, screen_point, resize_margin);

    if (top && left) {
        return HTTOPLEFT;
    }
    if (top && right) {
        return HTTOPRIGHT;
    }
    if (bottom && left) {
        return HTBOTTOMLEFT;
    }
    if (bottom && right) {
        return HTBOTTOMRIGHT;
    }
    if (left) {
        return HTLEFT;
    }
    if (right) {
        return HTRIGHT;
    }
    if (top) {
        return HTTOP;
    }
    if (bottom) {
        return HTBOTTOM;
    }
    if (alt_down) {
        return HTCAPTION;
    }
    return HTCLIENT;
}
