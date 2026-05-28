#ifndef WINDOW_HIT_TEST_H
#define WINDOW_HIT_TEST_H

#include <windows.h>

#define MAG_RESIZE_HIT_MARGIN 22

LRESULT mag_window_hit_test(RECT window_rect, POINT screen_point, int resize_margin, int alt_down);

#endif
