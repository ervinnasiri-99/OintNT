#include "mode.hpp"
#include "ui.hpp"
#include "wallpaper.hpp"

#include <mmsystem.h>
#include <shlobj.h>
#include <objbase.h>
#include <wincodec.h>
#include <winhttp.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>

namespace mode {

static std::atomic<int> g_mode{0};
static std::mutex g_png_lock;
static std::map<std::wstring, PngIcon> g_pngs;
static std::mutex g_weather_lock;
static Weather g_weather;
static std::atomic<bool> g_weather_fetching{false};

std::wstring asset_path(const wchar_t *filename) {
    return std::wstring(L"C:\\ProgramData\\OintNT\\shell\\") + filename;
}

ShellMode current() { return static_cast<ShellMode>(g_mode.load()); }
bool is_win11() { return current() == ShellMode::Win11; }
bool is_win10() { return current() != ShellMode::Win11; }

const wchar_t *name(ShellMode m) {
    switch (m) {
        case ShellMode::Win10_22H2: return L"Windows 10 (22H2)";
        case ShellMode::Win10_1809: return L"Windows 10 (1809)";
        default: return L"Windows 11";
    }
}

static void apply_wallpaper_for(ShellMode m) {
    std::wstring wp;
    if (m == ShellMode::Win10_22H2) {
        wp = asset_path(L"wall_win10_22h2.jpg");
    } else if (m == ShellMode::Win10_1809) {
        wp = asset_path(L"wall_win10_1809.jpg");
    } else {
        wchar_t winDir[MAX_PATH] = L"C:\\Windows";
        GetWindowsDirectoryW(winDir, MAX_PATH);
        wp = std::wstring(winDir) + L"\\Web\\Wallpaper\\Windows\\img0.jpg";
    }
    if (GetFileAttributesW(wp.c_str()) != INVALID_FILE_ATTRIBUTES) {
        RegSetKeyValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallPaper", REG_SZ,
                        wp.c_str(), static_cast<DWORD>((wp.size() + 1) * sizeof(wchar_t)));
    }
    wallpaper::paint();
}

void play_notify() {
    std::wstring wav;
    if (is_win10()) {
        wav = asset_path(L"notify_win10.wav");
    } else {
        wchar_t winDir[MAX_PATH] = L"C:\\Windows";
        GetWindowsDirectoryW(winDir, MAX_PATH);
        wav = std::wstring(winDir) + L"\\Media\\Windows Notify System Generic.wav";
    }
    if (GetFileAttributesW(wav.c_str()) != INVALID_FILE_ATTRIBUTES)
        PlaySoundW(wav.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

void play_startup() {
    std::wstring wav;
    if (is_win10()) {
        wav = asset_path(L"startup_win10.wav");
    } else {
        wchar_t winDir[MAX_PATH] = L"C:\\Windows";
        GetWindowsDirectoryW(winDir, MAX_PATH);
        wav = std::wstring(winDir) + L"\\Media\\Windows Unlock.wav";
    }
    if (GetFileAttributesW(wav.c_str()) != INVALID_FILE_ATTRIBUTES)
        PlaySoundW(wav.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

void play_volume_ding() {
    std::wstring wav;
    if (is_win10()) {
        wav = asset_path(L"vol_ding_win10.wav");
    } else {
        wchar_t winDir[MAX_PATH] = L"C:\\Windows";
        GetWindowsDirectoryW(winDir, MAX_PATH);
        wav = std::wstring(winDir) + L"\\Media\\Windows Background.wav";
    }
    if (GetFileAttributesW(wav.c_str()) != INVALID_FILE_ATTRIBUTES)
        PlaySoundW(wav.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

void init() {
    DWORD v = 0, sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, ui::kKey, L"ShellMode", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS && v <= 2) {
        g_mode.store(static_cast<int>(v));
    } else {
        g_mode.store(0);
    }
    apply_wallpaper_for(current());
    refresh_weather_async();
}

void set(ShellMode m, bool sound) {
    DWORD v = static_cast<DWORD>(m);
    g_mode.store(static_cast<int>(m));
    RegSetKeyValueW(HKEY_CURRENT_USER, ui::kKey, L"ShellMode", REG_DWORD, &v, sizeof v);
    ui::to_android(L"shellmode", m == ShellMode::Win10_22H2 ? L"win10_22h2" : (m == ShellMode::Win10_1809 ? L"win10_1809" : L"win11"));
    apply_wallpaper_for(m);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    if (sound) play_notify();
}

const PngIcon &png(const wchar_t *filename) {
    static const PngIcon empty{};
    std::lock_guard lock(g_png_lock);
    auto it = g_pngs.find(filename);
    if (it != g_pngs.end()) return it->second;

    PngIcon out{};
    std::wstring path = asset_path(filename);
    IWICImagingFactory *wic = nullptr;
    IWICBitmapDecoder *dec = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *conv = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void **>(&wic)))) {
        if (SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
            SUCCEEDED(dec->GetFrame(0, &frame)) &&
            SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
            SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
            UINT w = 0, h = 0;
            if (SUCCEEDED(frame->GetSize(&w, &h)) && w > 0 && h > 0) {
                BITMAPINFO bi{};
                bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
                bi.bmiHeader.biWidth = static_cast<LONG>(w);
                bi.bmiHeader.biHeight = -static_cast<LONG>(h);
                bi.bmiHeader.biPlanes = 1;
                bi.bmiHeader.biBitCount = 32;
                void *bits = nullptr;
                HBITMAP hbm = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
                if (hbm && bits) {
                    if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, w * h * 4, static_cast<BYTE *>(bits)))) {
                        out.bmp = hbm;
                        out.w = static_cast<int>(w);
                        out.h = static_cast<int>(h);
                    } else {
                        DeleteObject(hbm);
                    }
                }
            }
        }
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (wic) wic->Release();
    return g_pngs.emplace(filename, out).first->second;
}

HwState hw() {
    HwState s{};
    FILE *f = _wfopen(L"C:\\ProgramData\\OintNT\\hw_state.txt", L"r");
    if (!f) return s;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        int val = 0;
        if (sscanf(line, "battery=%d", &val) == 1) s.battery = val;
        else if (sscanf(line, "charging=%d", &val) == 1) s.charging = val != 0;
        else if (sscanf(line, "volume=%d", &val) == 1) s.volume = val;
        else if (sscanf(line, "brightness=%d", &val) == 1) s.brightness = val;
        else if (sscanf(line, "wifi=%d", &val) == 1) s.wifi = val;
    }
    fclose(f);
    return s;
}

Weather weather() {
    std::lock_guard lock(g_weather_lock);
    return g_weather;
}

static std::wstring wmo_label(int code) {
    if (code == 0) return L"Sunny";
    if (code <= 2) return L"Partly sunny";
    if (code == 3) return L"Cloudy";
    if (code <= 48) return L"Foggy";
    if (code <= 67) return L"Rain";
    if (code <= 77) return L"Snow";
    return L"Storm";
}

void refresh_weather_async() {
    if (g_weather_fetching.exchange(true)) return;
    HANDLE t = CreateThread(nullptr, 0, [](void *) -> DWORD {
        HINTERNET hSession = WinHttpOpen(L"OintNT/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (hSession) {
            HINTERNET hConn = WinHttpConnect(hSession, L"api.open-meteo.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
            if (hConn) {
                HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET",
                    L"/v1/forecast?latitude=36.8969&longitude=30.7133&current_weather=true",
                    nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
                if (hReq) {
                    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                        WinHttpReceiveResponse(hReq, nullptr)) {
                        std::string body;
                        DWORD avail = 0;
                        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                            size_t old = body.size();
                            body.resize(old + avail);
                            DWORD read = 0;
                            WinHttpReadData(hReq, body.data() + old, avail, &read);
                            body.resize(old + read);
                            if (body.size() > 8192) break;
                        }
                        // Minimal parse: "temperature":21.5 and "weathercode":1
                        const char *cw = strstr(body.c_str(), "\"current_weather\":{");
                        const char *base = cw ? cw : body.c_str();
                        const char *tp = strstr(base, "\"temperature\":");
                        const char *cp = strstr(base, "\"weathercode\":");
                        if (tp) {
                            double temp = atof(tp + 14);
                            int code = cp ? atoi(cp + 14) : 1;
                            std::lock_guard lock(g_weather_lock);
                            g_weather.temp_c = static_cast<int>(temp + (temp >= 0 ? 0.5 : -0.5));
                            g_weather.code = code;
                            g_weather.label = wmo_label(code);
                            g_weather.ready = true;
                        }
                    }
                    WinHttpCloseHandle(hReq);
                }
                WinHttpCloseHandle(hConn);
            }
            WinHttpCloseHandle(hSession);
        }
        g_weather_fetching.store(false);
        return 0;
    }, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

}  // namespace mode
