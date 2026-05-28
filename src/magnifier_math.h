#ifndef MAGNIFIER_MATH_H
#define MAGNIFIER_MATH_H

#include <windows.h>

#define MAG_MIN_ZOOM 1.1
#define MAG_MAX_ZOOM 8.0
#define MAG_ZOOM_STEP 0.25
#define MAG_WINDOW_STEP_X 80
#define MAG_WINDOW_STEP_Y 50
#define MAG_MIN_WINDOW_WIDTH 180
#define MAG_MIN_WINDOW_HEIGHT 120
#define MAG_FRAME_INSET 4
#define MAG_FRAME_RADIUS 12
#define MAG_FRAME_STROKE 2

double mag_clamp_zoom(double zoom);
double mag_adjust_zoom(double zoom, int direction);
RECT mag_compute_source_rect(POINT center, int window_width, int window_height, double zoom, RECT bounds);
POINT mag_map_client_to_source(POINT client, int window_width, int window_height, RECT source_rect);
RECT mag_content_rect(RECT client_rect);
POINT mag_map_framed_client_to_source(POINT client, RECT content_rect, RECT source_rect);
COLORREF mag_frame_color(void);
void mag_adjust_window_size(HWND hwnd, int direction);

#endif
