#pragma once
#include <windows.h>
#include <string>

namespace mode {

enum class ShellMode : int {
    Win11 = 0,
    Win10_22H2 = 1,
    Win10_1809 = 2,
};

struct HwState {
    int battery = 100;
    bool charging = false;
    int volume = 65;
    int brightness = 50;
    int wifi = 1;  // 1=wifi, 2=cellular/eth, 0=offline
};

struct Weather {
    int temp_c = 22;
    int code = 2;  // WMO weather code (0=Clear, 1-3=Partly sunny, 51+=Rain)
    std::wstring label = L"Partly sunny";
    std::wstring city = L"Antalya";
    bool ready = false;
};

struct PngIcon {
    HBITMAP bmp = nullptr;
    int w = 0, h = 0;
};

void init();
ShellMode current();
const wchar_t *name(ShellMode m);
void set(ShellMode m, bool play_sound = true);
bool is_win10();
bool is_win11();

std::wstring asset_path(const wchar_t *filename);
const PngIcon &png(const wchar_t *filename);
void play_notify();
void play_startup();
void play_volume_ding();

HwState hw();
Weather weather();
void refresh_weather_async();

}  // namespace mode
