#pragma once
#include <windows.h>

namespace flyouts {
void init();
void hide_all();
bool any_shown();

void toggle_quick();     // Win11 Quick Settings / Win10 Action Center
void toggle_calendar();  // Win11 Calendar+Notifications / Win10 Clock+Calendar
void toggle_volume();    // Win10 Volume slider flyout
void toggle_widgets();   // Win11 Widgets / Win10 22H2 News & Interests / Win10 1809 People

void show_preview(HWND target, RECT anchor);
void hide_preview();
}  // namespace flyouts
