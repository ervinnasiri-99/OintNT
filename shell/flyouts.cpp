#include "flyouts.hpp"
#include "canvas.hpp"
#include "mode.hpp"
#include "taskbar.hpp"
#include "ui.hpp"

#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <string>

using ui::px;

namespace flyouts {

enum class Kind { None, Quick, Calendar, Volume, Widgets };
static HWND g_win = nullptr;
static HWND g_prev_win = nullptr;
static HWND g_prev_target = nullptr;
static Kind g_kind = Kind::None;
static int g_w = 0, g_h = 0, g_x = 0, g_y = 0;
static int g_vol_override = -1, g_bri_override = -1;

static void draw_panel();

static int days_in_month(int y, int m) {
    static const int d[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int n = d[(m - 1) % 12];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) n = 29;
    return n;
}

static int first_weekday(int y, int m) {
    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(y);
    st.wMonth = static_cast<WORD>(m);
    st.wDay = 1;
    FILETIME ft{};
    SystemTimeToFileTime(&st, &ft);
    FileTimeToSystemTime(&ft, &st);
    return st.wDayOfWeek;  // 0=Sun..6=Sat
}

static void draw_slider(Canvas &c, RECT r, int pct, COLORREF accent, COLORREF track, COLORREF thumb) {
    int cy = (r.top + r.bottom) / 2;
    c.round({r.left, cy - px(2), r.right, cy + px(2)}, px(2), track);
    int fillW = (r.right - r.left) * std::clamp(pct, 0, 100) / 100;
    if (fillW > 0) c.round({r.left, cy - px(2), r.left + fillW, cy + px(2)}, px(2), accent);
    int tx = r.left + fillW;
    c.round({tx - px(7), cy - px(7), tx + px(7), cy + px(7)}, px(7), thumb);
    c.round({tx - px(4), cy - px(4), tx + px(4), cy + px(4)}, px(4), accent);
}

static void draw_quick(Canvas &c) {
    const bool w10 = mode::is_win10();
    const bool light = !w10 && GetRValue(ui::kText) < 128;
    const COLORREF bg = w10 ? RGB(31, 31, 31) : (light ? RGB(243, 245, 249) : RGB(36, 36, 36));
    const COLORREF card = w10 ? RGB(45, 45, 45) : (light ? RGB(255, 255, 255) : RGB(48, 48, 48));
    const COLORREF txt = w10 ? RGB(245, 245, 245) : ui::kText;
    const COLORREF sub = w10 ? RGB(170, 170, 170) : ui::kFaint;
    const COLORREF acc = w10 ? RGB(0, 120, 215) : RGB(0, 103, 192);
    const COLORREF brd = w10 ? RGB(60, 60, 60) : ui::kBorder;

    c.mica(g_x, g_y, bg, w10 ? 225 : 215);
    mode::HwState hw = mode::hw();
    if (g_vol_override >= 0) hw.volume = g_vol_override;
    if (g_bri_override >= 0) hw.brightness = g_bri_override;

    if (w10) {
        // Windows 10 Action Center (full height right sidebar)
        c.fill({0, 0, 1, g_h}, brd);
        c.text(L"Action Center", {px(16), px(14), g_w - px(16), px(38)}, txt, ui::font(14, true));
        c.text(L"No new notifications", {px(16), g_h / 3, g_w - px(16), g_h / 3 + px(28)}, sub, ui::font(13), DT_CENTER);

        // Bottom 4x2 Quick Action tiles
        const wchar_t *labels[8] = {L"Wi-Fi", L"OintNT", L"Perf HUD", L"Store", L"Win 11", L"Win 10 22H2", L"Win 10 1809", L"Settings"};
        const wchar_t icons[8] = {0xE701, 0xE713, 0xE9D9, 0xE719, 0xE770, 0xE770, 0xE770, 0xE713};
        const bool active[8] = {hw.wifi > 0, false, false, false, mode::current() == mode::ShellMode::Win11,
                                mode::current() == mode::ShellMode::Win10_22H2, mode::current() == mode::ShellMode::Win10_1809, false};
        int tileY = g_h - px(196), tileW = (g_w - px(24) - px(18)) / 4, tileH = px(58);
        for (int i = 0; i < 8; i++) {
            int col = i % 4, row = i / 4;
            RECT tr = {px(12) + col * (tileW + px(6)), tileY + row * (tileH + px(6)),
                       px(12) + col * (tileW + px(6)) + tileW, tileY + row * (tileH + px(6)) + tileH};
            c.fill(tr, active[i] ? acc : card);
            c.symbol(icons[i], {tr.left + px(6), tr.top + px(6), tr.left + px(28), tr.top + px(28)}, txt, 15);
            c.text(labels[i], {tr.left + px(6), tr.bottom - px(22), tr.right - px(4), tr.bottom - px(4)}, txt, ui::font(10));
        }
        // Brightness slider (22H2)
        int sy = g_h - px(52);
        c.symbol(0xE706, {px(12), sy, px(36), sy + px(28)}, txt, 15);
        draw_slider(c, {px(42), sy, g_w - px(20), sy + px(28)}, hw.brightness, acc, RGB(80, 80, 80), RGB(255, 255, 255));
    } else {
        // Windows 11 Quick Settings rounded card
        const wchar_t *labels[6] = {L"Wi-Fi", L"OintNT", L"Perf HUD", L"Win 11", L"Win 10 22H2", L"Win 10 1809"};
        const wchar_t icons[6] = {0xE701, 0xE713, 0xE9D9, 0xE770, 0xE770, 0xE770};
        const bool active[6] = {hw.wifi > 0, false, false, mode::current() == mode::ShellMode::Win11,
                                mode::current() == mode::ShellMode::Win10_22H2, mode::current() == mode::ShellMode::Win10_1809};
        int pad = px(16), gap = px(10), tileW = (g_w - 2 * pad - 2 * gap) / 3, tileH = px(48);
        for (int i = 0; i < 6; i++) {
            int col = i % 3, row = i / 3;
            RECT tr = {pad + col * (tileW + gap), pad + row * (tileH + px(24)),
                       pad + col * (tileW + gap) + tileW, pad + row * (tileH + px(24)) + tileH};
            c.round(tr, px(6), active[i] ? acc : card);
            c.symbol(icons[i], tr, active[i] ? RGB(255, 255, 255) : txt, 17);
            c.text(labels[i], {tr.left, tr.bottom + px(4), tr.right, tr.bottom + px(20)}, txt, ui::font(11), DT_CENTER);
        }
        // Brightness slider
        int by = pad + 2 * (tileH + px(24)) + px(12);
        c.symbol(0xE706, {pad, by, pad + px(28), by + px(28)}, txt, 16);
        draw_slider(c, {pad + px(36), by, g_w - pad, by + px(28)}, hw.brightness, acc, brd, RGB(255, 255, 255));
        // Volume slider
        int vy = by + px(42);
        c.symbol(0xE767, {pad, vy, pad + px(28), vy + px(28)}, txt, 16);
        draw_slider(c, {pad + px(36), vy, g_w - pad, vy + px(28)}, hw.volume, acc, brd, RGB(255, 255, 255));
        // Footer battery bar
        c.fill({0, g_h - px(44), g_w, g_h}, light ? RGB(234, 238, 244) : RGB(28, 28, 28));
        c.fill({0, g_h - px(44), g_w, g_h - px(43)}, brd);
        wchar_t bat[32];
        wsprintfW(bat, L"%d%%%s", hw.battery, hw.charging ? L" Charging" : L"");
        c.symbol(hw.charging ? 0xE83E : 0xE83F, {pad, g_h - px(40), pad + px(24), g_h - px(4)}, txt, 15);
        c.text(bat, {pad + px(28), g_h - px(40), g_w - px(50), g_h - px(4)}, txt, ui::font(12));
        c.symbol(0xE713, {g_w - px(44), g_h - px(40), g_w - px(12), g_h - px(4)}, txt, 15);
        c.panel(px(8), brd);
    }
}

static void draw_calendar(Canvas &c) {
    const bool w10 = mode::is_win10();
    const bool light = !w10 && GetRValue(ui::kText) < 128;
    const COLORREF bg = w10 ? RGB(31, 31, 31) : (light ? RGB(245, 247, 250) : RGB(36, 36, 36));
    const COLORREF txt = w10 ? RGB(245, 245, 245) : ui::kText;
    const COLORREF sub = w10 ? RGB(170, 170, 170) : ui::kFaint;
    const COLORREF acc = w10 ? RGB(0, 120, 215) : RGB(0, 103, 192);
    const COLORREF brd = w10 ? RGB(60, 60, 60) : ui::kBorder;

    c.mica(g_x, g_y, bg, 225);
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t timeStr[64], dateStr[64];
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, nullptr, timeStr, 64);
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_LONGDATE, &st, nullptr, dateStr, 64, nullptr);

    int pad = px(18);
    c.text(timeStr, {pad, px(14), g_w - pad, px(54)}, txt, ui::font(26));
    c.text(dateStr, {pad, px(54), g_w - pad, px(76)}, acc, ui::font(12));
    c.fill({pad, px(84), g_w - pad, px(85)}, brd);

    const wchar_t *wd[7] = {L"Su", L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa"};
    int cw = (g_w - 2 * pad) / 7, gy = px(96);
    for (int i = 0; i < 7; i++)
        c.text(wd[i], {pad + i * cw, gy, pad + (i + 1) * cw, gy + px(22)}, sub, ui::font(11), DT_CENTER);

    int first = first_weekday(st.wYear, st.wMonth);
    int total = days_in_month(st.wYear, st.wMonth);
    int row = 0, col = first;
    for (int d = 1; d <= total; d++) {
        RECT cell = {pad + col * cw, gy + px(26) + row * px(32), pad + (col + 1) * cw, gy + px(26) + (row + 1) * px(32)};
        if (d == st.wDay) {
            int cx = (cell.left + cell.right) / 2, cy = (cell.top + cell.bottom) / 2;
            c.round({cx - px(14), cy - px(14), cx + px(14), cy + px(14)}, w10 ? 0 : px(14), acc);
        }
        wchar_t ds[8];
        wsprintfW(ds, L"%d", d);
        c.text(ds, cell, d == st.wDay ? RGB(255, 255, 255) : txt, ui::font(12), DT_CENTER);
        if (++col == 7) { col = 0; row++; }
    }
    if (!w10) c.panel(px(8), brd);
    else c.fill({0, 0, g_w, 1}, brd);
}

static void draw_volume(Canvas &c) {
    c.mica(g_x, g_y, RGB(31, 31, 31), 230);
    mode::HwState hw = mode::hw();
    if (g_vol_override >= 0) hw.volume = g_vol_override;
    if (g_bri_override >= 0) hw.brightness = g_bri_override;
    c.text(L"Speakers (OintNT Audio)", {px(16), px(12), g_w - px(16), px(32)}, RGB(245, 245, 245), ui::font(12));
    c.symbol(0xE767, {px(14), px(42), px(42), px(72)}, RGB(245, 245, 245), 18);
    draw_slider(c, {px(48), px(42), g_w - px(52), px(72)}, hw.volume, RGB(0, 120, 215), RGB(80, 80, 80), RGB(255, 255, 255));
    wchar_t vs[16];
    wsprintfW(vs, L"%d", hw.volume);
    c.text(vs, {g_w - px(46), px(42), g_w - px(12), px(72)}, RGB(245, 245, 245), ui::font(16), DT_RIGHT);
    c.fill({0, 0, g_w, 1}, RGB(60, 60, 60));
}

static void draw_widgets(Canvas &c) {
    const bool w10 = mode::is_win10();
    const bool light = !w10 && GetRValue(ui::kText) < 128;
    const COLORREF bg = w10 ? RGB(31, 31, 31) : (light ? RGB(243, 246, 250) : RGB(34, 34, 34));
    const COLORREF card = w10 ? RGB(44, 44, 44) : (light ? RGB(255, 255, 255) : RGB(48, 48, 48));
    const COLORREF txt = w10 ? RGB(245, 245, 245) : ui::kText;
    const COLORREF sub = w10 ? RGB(170, 170, 170) : ui::kFaint;
    c.mica(g_x, g_y, bg, 220);

    mode::Weather w = mode::weather();
    mode::HwState hw = mode::hw();
    if (g_vol_override >= 0) hw.volume = g_vol_override;
    if (g_bri_override >= 0) hw.brightness = g_bri_override;
    int pad = px(16);
    c.text(mode::current() == mode::ShellMode::Win10_1809 ? L"People & OintNT" : L"Widgets & Weather",
           {pad, px(12), g_w - pad, px(36)}, txt, ui::font(14, true));

    // Weather card
    RECT wc = {pad, px(44), g_w - pad, px(142)};
    c.round(wc, w10 ? px(2) : px(8), card);
    const auto &wi = mode::png(w.code == 0 ? L"weather_clear.png" : L"weather_sun.png");
    if (wi.bmp) c.bitmap(wi.bmp, wi.w, wi.h, wc.left + px(14), wc.top + px(22), px(44), px(44));
    wchar_t tbuf[32];
    wsprintfW(tbuf, L"%d\u00B0C", w.temp_c);
    c.text(tbuf, {wc.left + px(68), wc.top + px(16), wc.right - px(12), wc.top + px(54)}, txt, ui::font(24, true));
    std::wstring desc = w.city + L"  •  " + w.label;
    c.text(desc.c_str(), {wc.left + px(68), wc.top + px(56), wc.right - px(12), wc.bottom - px(12)}, sub, ui::font(12));

    // OintNT System Card
    RECT sc = {pad, px(154), g_w - pad, g_h - pad};
    c.round(sc, w10 ? px(2) : px(8), card);
    c.text(L"OintNT Shell & Hardware", {sc.left + px(14), sc.top + px(12), sc.right - px(14), sc.top + px(34)}, txt, ui::font(12, true));
    wchar_t info[128];
    wsprintfW(info, L"Mode: %s\nBattery: %d%%   Volume: %d%%\nDriver: OintPanVK Zenith v27.0.0",
              mode::name(mode::current()), hw.battery, hw.volume);
    c.text(info, {sc.left + px(14), sc.top + px(38), sc.right - px(14), sc.bottom - px(10)}, sub, ui::font(11), DT_WORDBREAK);
    if (!w10) c.panel(px(8), ui::kBorder);
}

static void draw_panel() {
    if (!g_win || g_kind == Kind::None) return;
    Canvas c(g_w, g_h);
    if (g_kind == Kind::Quick) draw_quick(c);
    else if (g_kind == Kind::Calendar) draw_calendar(c);
    else if (g_kind == Kind::Volume) draw_volume(c);
    else if (g_kind == Kind::Widgets) draw_widgets(c);
    c.show(g_win, g_x, g_y);
}

static void handle_click(int x, int y) {
    const bool w10 = mode::is_win10();
    if (g_kind == Kind::Quick) {
        if (w10) {
            int tileY = g_h - px(196), tileW = (g_w - px(24) - px(18)) / 4, tileH = px(58);
            for (int i = 0; i < 8; i++) {
                int col = i % 4, row = i / 4;
                RECT tr = {px(12) + col * (tileW + px(6)), tileY + row * (tileH + px(6)),
                           px(12) + col * (tileW + px(6)) + tileW, tileY + row * (tileH + px(6)) + tileH};
                if (x >= tr.left && x < tr.right && y >= tr.top && y < tr.bottom) {
                    if (i == 1 || i == 7) { hide_all(); ui::to_android(L"menu", L""); }
                    else if (i == 2) { ui::to_android(L"hud", L""); }
                    else if (i == 3) { hide_all(); ui::to_android(L"programs", L""); }
                    else if (i == 4) { hide_all(); mode::set(mode::ShellMode::Win11); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    else if (i == 5) { hide_all(); mode::set(mode::ShellMode::Win10_22H2); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    else if (i == 6) { hide_all(); mode::set(mode::ShellMode::Win10_1809); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    return;
                }
            }
            int sy = g_h - px(52);
            if (y >= sy && y <= sy + px(30) && x >= px(42) && x <= g_w - px(20)) {
                int pct = std::clamp((x - px(42)) * 100 / std::max(1, g_w - px(62)), 5, 100);
                wchar_t buf[16]; wsprintfW(buf, L"%d", pct);
                g_bri_override = pct;
                ui::to_android(L"brightness", buf);
                draw_panel();
            }
        } else {
            int pad = px(16), gap = px(10), tileW = (g_w - 2 * pad - 2 * gap) / 3, tileH = px(48);
            for (int i = 0; i < 6; i++) {
                int col = i % 3, row = i / 3;
                RECT tr = {pad + col * (tileW + gap), pad + row * (tileH + px(24)),
                           pad + col * (tileW + gap) + tileW, pad + row * (tileH + px(24)) + tileH};
                if (x >= tr.left && x < tr.right && y >= tr.top && y < tr.bottom) {
                    if (i == 1) { hide_all(); ui::to_android(L"menu", L""); }
                    else if (i == 2) { ui::to_android(L"hud", L""); }
                    else if (i == 3) { hide_all(); mode::set(mode::ShellMode::Win11); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    else if (i == 4) { hide_all(); mode::set(mode::ShellMode::Win10_22H2); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    else if (i == 5) { hide_all(); mode::set(mode::ShellMode::Win10_1809); SendMessageW(taskbar::window(), taskbar::look_message(), 0, 0); }
                    return;
                }
            }
            int by = pad + 2 * (tileH + px(24)) + px(12);
            int vy = by + px(42);
            if (y >= by && y <= by + px(30) && x >= pad + px(36)) {
                int pct = std::clamp((x - (pad + px(36))) * 100 / std::max(1, g_w - 2 * pad - px(36)), 5, 100);
                wchar_t buf[16]; wsprintfW(buf, L"%d", pct);
                g_bri_override = pct;
                ui::to_android(L"brightness", buf);
                draw_panel();
            } else if (y >= vy && y <= vy + px(30) && x >= pad + px(36)) {
                int pct = std::clamp((x - (pad + px(36))) * 100 / std::max(1, g_w - 2 * pad - px(36)), 0, 100);
                wchar_t buf[16]; wsprintfW(buf, L"%d", pct);
                g_vol_override = pct;
                ui::to_android(L"volume", buf);
                mode::play_volume_ding();
                draw_panel();
            } else if (y >= g_h - px(44) && x >= g_w - px(52)) {
                hide_all();
                ui::to_android(L"menu", L"");
            }
        }
    } else if (g_kind == Kind::Volume) {
        if (x >= px(48) && x <= g_w - px(52)) {
            int pct = std::clamp((x - px(48)) * 100 / std::max(1, g_w - px(100)), 0, 100);
            wchar_t buf[16]; wsprintfW(buf, L"%d", pct);
            g_vol_override = pct;
            ui::to_android(L"volume", buf);
            mode::play_volume_ding();
            draw_panel();
        }
    }
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) hide_all();
            return 0;
        case WM_TIMER:
            if (g_kind == Kind::Calendar) draw_panel();
            return 0;
        case WM_LBUTTONUP: {
            POINT p = Canvas::pointer(w, lp);
            handle_click(p.x, p.y);
            return 0;
        }
    }
    return DefWindowProcW(w, msg, wp, lp);
}

static LRESULT CALLBACK prev_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONUP && g_prev_target) {
        POINT p = Canvas::pointer(w, lp);
        RECT rc;
        GetClientRect(w, &rc);
        if (p.x >= rc.right - px(28) && p.y <= px(28)) {
            PostMessageW(g_prev_target, WM_CLOSE, 0, 0);
        } else {
            taskbar::bring(g_prev_target);
        }
        hide_preview();
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

void init() {
    g_win = ui::popup(L"PntFlyout", proc);
    g_prev_win = ui::popup(L"PntPreview", prev_proc, WS_EX_NOACTIVATE);
}

void hide_all() {
    g_kind = Kind::None;
    if (g_win) {
        KillTimer(g_win, 1);
        ShowWindow(g_win, SW_HIDE);
    }
    hide_preview();
}

bool any_shown() { return g_kind != Kind::None; }

static void open_kind(Kind k) {
    if (g_kind == k) { hide_all(); return; }
    hide_all();
    g_kind = k;
    RECT work = ui::work_area();
    const bool w10 = mode::is_win10();
    int gap = w10 ? 0 : px(12);
    if (k == Kind::Quick) {
        g_w = px(w10 ? 360 : 340);
        g_h = w10 ? (work.bottom - work.top) : px(310);
        g_x = work.right - g_w - gap;
        g_y = work.bottom - g_h - gap;
    } else if (k == Kind::Calendar) {
        g_w = px(320);
        g_h = px(315);
        g_x = work.right - g_w - gap;
        g_y = work.bottom - g_h - gap;
        SetTimer(g_win, 1, 1000, nullptr);
    } else if (k == Kind::Volume) {
        g_w = px(310);
        g_h = px(88);
        g_x = work.right - g_w - gap;
        g_y = work.bottom - g_h - gap;
    } else if (k == Kind::Widgets) {
        g_w = px(340);
        g_h = px(260);
        g_x = (mode::current() == mode::ShellMode::Win11) ? (work.left + px(12)) : (work.right - g_w - gap);
        g_y = work.bottom - g_h - gap;
    }
    draw_panel();
    ShowWindow(g_win, SW_SHOW);
    SetForegroundWindow(g_win);
}

void toggle_quick() { open_kind(Kind::Quick); }
void toggle_calendar() { open_kind(Kind::Calendar); }
void toggle_volume() { open_kind(Kind::Volume); }
void toggle_widgets() { open_kind(Kind::Widgets); }

void show_preview(HWND target, RECT anchor) {
    if (!g_prev_win || !target || !IsWindow(target)) return;
    g_prev_target = target;
    int w = px(210), h = px(136);
    Canvas c(w, h);
    const bool w10 = mode::is_win10();
    c.fill({0, 0, w, h}, w10 ? RGB(31, 31, 31) : ui::kPanel);
    wchar_t title[128] = L"";
    GetWindowTextW(target, title, 128);
    c.text(title, {px(10), px(6), w - px(30), px(26)}, w10 ? RGB(245, 245, 245) : ui::kText, ui::font(11));
    c.symbol(0xE8BB, {w - px(26), px(4), w - px(4), px(26)}, RGB(232, 17, 35), 10);
    // Live window snapshot via PrintWindow
    RECT wr{};
    GetWindowRect(target, &wr);
    int sw = std::max(1, static_cast<int>(wr.right - wr.left)), sh = std::max(1, static_cast<int>(wr.bottom - wr.top));
    HDC src = CreateCompatibleDC(c.dc);
    HBITMAP bm = CreateCompatibleBitmap(c.dc, sw, sh);
    HGDIOBJ old = SelectObject(src, bm);
    PrintWindow(target, src, PW_RENDERFULLCONTENT);
    SetStretchBltMode(c.dc, HALFTONE);
    StretchBlt(c.dc, px(8), px(30), w - px(16), h - px(38), src, 0, 0, sw, sh, SRCCOPY);
    SelectObject(src, old);
    DeleteObject(bm);
    DeleteDC(src);
    if (!w10) c.panel(px(6), ui::kBorder);
    RECT work = ui::work_area();
    int x = std::clamp<int>((anchor.left + anchor.right - w) / 2, work.left + px(4), work.right - w - px(4));
    int y = anchor.top - h - px(6);
    c.show(g_prev_win, x, y);
    ShowWindow(g_prev_win, SW_SHOWNOACTIVATE);
}

void hide_preview() {
    g_prev_target = nullptr;
    if (g_prev_win) ShowWindow(g_prev_win, SW_HIDE);
}

}  // namespace flyouts
