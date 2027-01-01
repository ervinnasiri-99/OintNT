#include "win10_start.hpp"
#include "canvas.hpp"
#include "mode.hpp"
#include "programs.hpp"
#include "taskbar.hpp"
#include "ui.hpp"

#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using ui::px;

namespace win10_start {

static HWND g_win = nullptr;
static bool g_shown = false;
static int g_w = 0, g_h = 0, g_x = 0, g_y = 0;

struct Tile {
    RECT r;
    const wchar_t *label;
    const wchar_t *png;
    wchar_t glyph;
    COLORREF color1809;
    int action;  // 1=Store, 2=Explorer, 3=Edge, 4=Settings/OintNT, 5=CMD, 6=TaskMgr, 7=Weather, 8=Notepad
};
static std::vector<Tile> g_tiles;

struct AppRow {
    RECT r;
    const wchar_t *name;
    const wchar_t *cmd;
    const wchar_t *args;
    wchar_t glyph;
};
static std::vector<AppRow> g_rows;

static void build_layout() {
    g_tiles.clear();
    g_rows.clear();
    const int railW = px(48);
    const int listX = railW + px(12);
    const int listW = px(220);

    // Middle column: Most used + A-Z apps
    struct DefApp { const wchar_t *n; const wchar_t *c; const wchar_t *a; wchar_t g; };
    static const DefApp kApps[] = {
        {L"Settings", L"ointnt:menu", nullptr, 0xE713},
        {L"File Explorer", L"explorer.exe", L"C:\\", 0xE8B7},
        {L"Microsoft Edge", L"msedge.exe", nullptr, 0xE774},
        {L"Notepad", L"notepad.exe", nullptr, 0xE70B},
        {L"Command Prompt", L"cmd.exe", nullptr, 0xE756},
        {L"Task Manager", L"taskmgr.exe", nullptr, 0xE9D9},
        {L"Control Panel", L"control.exe", nullptr, 0xE713},
        {L"Registry Editor", L"regedit.exe", nullptr, 0xE74C},
        {L"Steam", L"C:\\Program Files (x86)\\Steam\\Steam.exe", nullptr, 0xE7FC},
    };
    int y = px(38);
    for (int i = 0; i < 9; i++) {
        if (i == 5) y += px(24);  // Section gap for A-Z
        g_rows.push_back({{listX, y, listX + listW, y + px(34)}, kApps[i].n, kApps[i].c, kApps[i].a, kApps[i].g});
        y += px(36);
    }

    // Right column: Live Tiles (3 columns x 96px wide)
    const int tx = listX + listW + px(22);
    const int ty = px(42);
    const int u = px(94);   // 1x1 medium tile
    const int g = px(4);    // 4px Win10 tile gap

    // Row 1: Wide Microsoft Store (2x1) + Calculator/TaskMgr (1x1)
    g_tiles.push_back({{tx, ty, tx + 2 * u + g, ty + u}, L"Microsoft Store", L"store_win10.png", 0, RGB(0, 120, 215), 1});
    g_tiles.push_back({{tx + 2 * u + 2 * g, ty, tx + 3 * u + 2 * g, ty + u}, L"Task Manager", nullptr, 0xE9D9, RGB(0, 120, 215), 6});

    // Row 2: File Explorer (1x1) + Command Prompt (1x1) + Steam/Xbox Green (1x1)
    int r2 = ty + u + g;
    g_tiles.push_back({{tx, r2, tx + u, r2 + u}, L"File Explorer", L"win10_explorer.png", 0, RGB(0, 120, 215), 2});
    g_tiles.push_back({{tx + u + g, r2, tx + 2 * u + g, r2 + u}, L"Command Prompt", nullptr, 0xE756, RGB(0, 120, 215), 5});
    g_tiles.push_back({{tx + 2 * u + 2 * g, r2, tx + 3 * u + 2 * g, r2 + u}, L"OintNT Games", L"ointnt_tray.png", 0, RGB(16, 124, 16), 4});

    // Row 3: Edge (1x1) + Notepad (1x1) + Live Weather (1x1)
    int r3 = r2 + u + g;
    const bool w18 = (mode::current() == mode::ShellMode::Win10_1809);
    g_tiles.push_back({{tx, r3, tx + u, r3 + u}, L"Microsoft Edge", w18 ? L"edge_legacy.png" : L"edge_chromium.png", 0, RGB(0, 120, 215), 3});
    g_tiles.push_back({{tx + u + g, r3, tx + 2 * u + g, r3 + u}, L"Notepad", nullptr, 0xE70B, RGB(0, 120, 215), 8});
    g_tiles.push_back({{tx + 2 * u + 2 * g, r3, tx + 3 * u + 2 * g, r3 + u}, L"Weather", nullptr, 0, RGB(0, 120, 215), 7});

    // Row 4: Wide Settings / OintNT (2x1) + Mail (1x1)
    int r4 = r3 + u + g;
    g_tiles.push_back({{tx, r4, tx + 2 * u + g, r4 + u}, L"OintNT Settings", nullptr, 0xE713, RGB(0, 120, 215), 4});
    g_tiles.push_back({{tx + 2 * u + 2 * g, r4, tx + 3 * u + 2 * g, r4 + u}, L"Mail", L"mail_win10.png", 0, RGB(0, 120, 215), 4});
}

static void draw() {
    if (!g_win || !g_shown) return;
    Canvas c(g_w, g_h);
    const bool w18 = (mode::current() == mode::ShellMode::Win10_1809);
    const COLORREF txt = RGB(245, 245, 245);
    const COLORREF sub = RGB(180, 180, 180);

    // Sharp-cornered dark Acrylic background (#1F1F1F)
    c.mica(g_x, g_y, RGB(31, 31, 31), 232);
    c.fill({0, 0, g_w, 1}, RGB(60, 60, 60));
    c.fill({g_w - 1, 0, g_w, g_h}, RGB(60, 60, 60));

    // 1. Left 48px navigation rail
    const int railW = px(48);
    c.symbol(0xE700, {0, px(8), railW, px(48)}, txt, 15);
    c.symbol(0xE77B, {0, g_h - px(240), railW, g_h - px(192)}, txt, 15);  // User
    c.symbol(0xE8A5, {0, g_h - px(192), railW, g_h - px(144)}, txt, 15);  // Documents
    c.symbol(0xEB9F, {0, g_h - px(144), railW, g_h - px(96)}, txt, 15);   // Pictures
    c.symbol(0xE713, {0, g_h - px(96), railW, g_h - px(48)}, txt, 15);    // Settings
    c.symbol(0xE7E8, {0, g_h - px(48), railW, g_h}, txt, 15);             // Power

    // 2. Middle column headers & app list
    const int listX = railW + px(12);
    c.text(L"Most used", {listX, px(12), listX + px(200), px(34)}, sub, ui::font(11));
    c.text(L"All apps", {listX, px(218), listX + px(200), px(238)}, sub, ui::font(11));
    for (const auto &row : g_rows) {
        RECT box = {row.r.left, row.r.top + px(3), row.r.left + px(28), row.r.bottom - px(3)};
        c.fill(box, w18 ? RGB(0, 120, 215) : RGB(48, 48, 48));
        c.symbol(row.glyph, box, txt, 14);
        c.text(row.name, {row.r.left + px(36), row.r.top, row.r.right, row.r.bottom}, txt, ui::font(12));
    }

    // 3. Right column: Live Tiles
    const int tx = listX + px(220) + px(22);
    c.text(w18 ? L"Productivity" : L"Explore", {tx, px(12), g_w - px(16), px(34)}, txt, ui::font(12));
    mode::Weather w = mode::weather();
    for (const auto &t : g_tiles) {
        // 1809: vibrant blue/green tiles; 22H2: theme-aware dark Fluent tiles (#323232)
        COLORREF bg = w18 ? t.color1809 : RGB(50, 50, 50);
        c.fill(t.r, bg);
        if (!w18) {
            c.fill({t.r.left, t.r.top, t.r.right, t.r.top + 1}, RGB(72, 72, 72));
        }
        if (t.action == 7) {
            // Live Weather tile!
            c.text(w.label.c_str(), {t.r.left + px(8), t.r.top + px(6), t.r.right - px(6), t.r.top + px(22)}, txt, ui::font(10));
            wchar_t tbuf[24];
            wsprintfW(tbuf, L"%d\u00B0", w.temp_c);
            c.text(tbuf, {t.r.left + px(8), t.r.top + px(24), t.r.right - px(8), t.r.top + px(64)}, txt, ui::font(26));
            c.text(w.city.c_str(), {t.r.left + px(8), t.r.bottom - px(22), t.r.right - px(6), t.r.bottom - px(4)}, txt, ui::font(10));
        } else {
            if (t.png) {
                const auto &img = mode::png(t.png);
                int side = px(32);
                if (img.bmp) c.bitmap(img.bmp, img.w, img.h, (t.r.left + t.r.right - side) / 2, (t.r.top + t.r.bottom - side) / 2 - px(6), side, side);
            } else if (t.glyph) {
                c.symbol(t.glyph, {t.r.left, t.r.top, t.r.right, t.r.bottom - px(16)}, txt, 24);
            }
            c.text(t.label, {t.r.left + px(8), t.r.bottom - px(22), t.r.right - px(6), t.r.bottom - px(4)}, txt, ui::font(10));
        }
    }
    c.show(g_win, g_x, g_y);
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) {
        hide();
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        POINT p = Canvas::pointer(w, lp);
        const int railW = px(48);
        if (p.x < railW) {
            if (p.y >= g_h - px(48)) { hide(); CloseHandle(ui::end_session(false)); }
            else if (p.y >= g_h - px(96)) { hide(); ui::to_android(L"menu", L""); }
            else if (p.y >= g_h - px(192)) { hide(); ui::open(L"explorer.exe", L"C:\\"); }
            return 0;
        }
        for (const auto &row : g_rows) {
            if (p.x >= row.r.left && p.x < row.r.right && p.y >= row.r.top && p.y < row.r.bottom) {
                hide();
                if (!wcscmp(row.cmd, L"ointnt:menu")) ui::to_android(L"menu", L"");
                else ui::open(row.cmd, row.args);
                return 0;
            }
        }
        for (const auto &t : g_tiles) {
            if (p.x >= t.r.left && p.x < t.r.right && p.y >= t.r.top && p.y < t.r.bottom) {
                hide();
                if (t.action == 1) ui::to_android(L"programs", L"");
                else if (t.action == 2) ui::open(L"explorer.exe", L"C:\\");
                else if (t.action == 3) ui::open(L"msedge.exe");
                else if (t.action == 4) ui::to_android(L"menu", L"");
                else if (t.action == 5) ui::open(L"cmd.exe");
                else if (t.action == 6) ui::open(L"taskmgr.exe");
                else if (t.action == 8) ui::open(L"notepad.exe");
                return 0;
            }
        }
    }
    return DefWindowProcW(w, msg, wp, lp);
}

void init() { g_win = ui::popup(L"PntWin10Start", proc); }
bool shown() { return g_shown; }
void hide() {
    g_shown = false;
    if (g_win) ShowWindow(g_win, SW_HIDE);
}

void toggle() {
    if (g_shown) { hide(); return; }
    RECT work = ui::work_area();
    g_w = std::min<int>(px(610), work.right - work.left);
    g_h = std::min<int>(px(460), work.bottom - work.top);
    g_x = work.left;
    g_y = work.bottom - g_h;
    g_shown = true;
    build_layout();
    draw();
    ShowWindow(g_win, SW_SHOW);
    SetForegroundWindow(g_win);
}

}  // namespace win10_start
