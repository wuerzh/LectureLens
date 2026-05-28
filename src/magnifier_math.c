#include "magnifier_math.h"

static int rect_width(RECT rect) {
    return rect.right - rect.left;
}

static int rect_height(RECT rect) {
    return rect.bottom - rect.top;
}

static int clamp_int(int value, int min_value, int max_value) {
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

double mag_clamp_zoom(double zoom) {
    if (zoom < MAG_MIN_ZOOM) {
        return MAG_MIN_ZOOM;
    }
    if (zoom > MAG_MAX_ZOOM) {
        return MAG_MAX_ZOOM;
    }
    return zoom;
}

double mag_adjust_zoom(double zoom, int direction) {
    if (direction > 0) {
        return mag_clamp_zoom(zoom + MAG_ZOOM_STEP);
    }
    if (direction < 0) {
        return mag_clamp_zoom(zoom - MAG_ZOOM_STEP);
    }
    return mag_clamp_zoom(zoom);
}

RECT mag_compute_source_rect(POINT center, int window_width, int window_height, double zoom, RECT bounds) {
    RECT source;
    int bounds_width = rect_width(bounds);
    int bounds_height = rect_height(bounds);
    int source_width;
    int source_height;
    int left;
    int top;

    zoom = mag_clamp_zoom(zoom);
    if (window_width < 1) {
        window_width = 1;
    }
    if (window_height < 1) {
        window_height = 1;
    }
    if (bounds_width < 1) {
        bounds_width = 1;
    }
    if (bounds_height < 1) {
        bounds_height = 1;
    }

    source_width = (int)((double)window_width / zoom + 0.5);
    source_height = (int)((double)window_height / zoom + 0.5);
    source_width = clamp_int(source_width, 1, bounds_width);
    source_height = clamp_int(source_height, 1, bounds_height);

    left = center.x - source_width / 2;
    top = center.y - source_height / 2;
    left = clamp_int(left, bounds.left, bounds.right - source_width);
    top = clamp_int(top, bounds.top, bounds.bottom - source_height);

    source.left = left;
    source.top = top;
    source.right = left + source_width;
    source.bottom = top + source_height;
    return source;
}

POINT mag_map_client_to_source(POINT client, int window_width, int window_height, RECT source_rect) {
    POINT mapped;
    int source_width = rect_width(source_rect);
    int source_height = rect_height(source_rect);

    if (window_width < 1) {
        window_width = 1;
    }
    if (window_height < 1) {
        window_height = 1;
    }
    if (source_width < 1) {
        source_width = 1;
    }
    if (source_height < 1) {
        source_height = 1;
    }

    client.x = clamp_int(client.x, 0, window_width - 1);
    client.y = clamp_int(client.y, 0, window_height - 1);

    mapped.x = source_rect.left + (client.x * source_width) / window_width;
    mapped.y = source_rect.top + (client.y * source_height) / window_height;
    mapped.x = clamp_int(mapped.x, source_rect.left, source_rect.right - 1);
    mapped.y = clamp_int(mapped.y, source_rect.top, source_rect.bottom - 1);
    return mapped;
}

RECT mag_content_rect(RECT client_rect) {
    RECT content = client_rect;
    int max_inset_x = rect_width(client_rect) / 3;
    int max_inset_y = rect_height(client_rect) / 3;
    int inset = MAG_FRAME_INSET;

    if (max_inset_x < inset) {
        inset = max_inset_x;
    }
    if (max_inset_y < inset) {
        inset = max_inset_y;
    }
    if (inset < 0) {
        inset = 0;
    }

    InflateRect(&content, -inset, -inset);
    return content;
}

POINT mag_map_framed_client_to_source(POINT client, RECT content_rect, RECT source_rect) {
    POINT relative;
    relative.x = client.x - content_rect.left;
    relative.y = client.y - content_rect.top;
    return mag_map_client_to_source(
        relative,
        rect_width(content_rect),
        rect_height(content_rect),
        source_rect);
}

COLORREF mag_frame_color(void) {
    return RGB(255, 210, 64);
}

void mag_adjust_window_size(HWND hwnd, int direction) {
    RECT rect;
    int width;
    int height;

    if (hwnd == NULL || !GetWindowRect(hwnd, &rect)) {
        return;
    }

    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    if (direction > 0) {
        width += MAG_WINDOW_STEP_X;
        height += MAG_WINDOW_STEP_Y;
    } else if (direction < 0) {
        width -= MAG_WINDOW_STEP_X;
        height -= MAG_WINDOW_STEP_Y;
    }

    if (width < MAG_MIN_WINDOW_WIDTH) {
        width = MAG_MIN_WINDOW_WIDTH;
    }
    if (height < MAG_MIN_WINDOW_HEIGHT) {
        height = MAG_MIN_WINDOW_HEIGHT;
    }

    SetWindowPos(hwnd, HWND_TOPMOST, rect.left, rect.top, width, height, SWP_NOACTIVATE);
}
