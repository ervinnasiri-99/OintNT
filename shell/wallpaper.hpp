#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>

namespace wallpaper {
void paint();  // reads the user's setting again; needs COM
void fit(LPARAM size);
bool sample_mica(int sx, int sy, int w, int h, unsigned int *dst_bgra, COLORREF tint, int tint_alpha);  // to a screen of another size, as WM_DISPLAYCHANGE tells it. It takes a moment: nobody waits for it
}
