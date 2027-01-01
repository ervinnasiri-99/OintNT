<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/ointnt-icon-dark.png">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/ointnt-icon-light.png">
    <img alt="OintNT Logo" src="docs/assets/ointnt-icon-dark.png" width="150">
  </picture>
</p>

<h1 align="center">OintNT</h1>

<p align="center">
  <strong>Run Windows apps &amp; 3D games natively on Android — tuned for ARM Mali &amp; MediaTek (PanVK)</strong>
</p>

<p align="center">
  <a href="https://github.com/ervinnasiri-99/OintNT/releases/latest"><img src="https://img.shields.io/github/v/release/ervinnasiri-99/OintNT?style=for-the-badge&color=10b981" alt="Latest Release"></a>
  <a href="https://github.com/ervinnasiri-99/OintPanVK/releases/latest"><img src="https://img.shields.io/badge/Driver-OintPanVK%20v1.0.0-4f46e5?style=for-the-badge" alt="OintPanVK Driver Pack"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0-blue?style=for-the-badge" alt="GPL-3.0"></a>
</p>

---

**OintNT** is a community fork of [PocketNT](https://github.com/everettjf/PocketNT) (`GPL-3.0`) that runs ARM64, x64, and 32-bit x86 Windows programs directly on Android without a virtual machine (using a user-mode NT kernel + Windows' own Prism translator), specifically enhanced for **ARM Mali / MediaTek** devices with **Mesa PanVK** Vulkan drivers, gaming HUD, and touch-first controls.

## Key Features

- **Mali-G57 / PanVK Performance Breakthrough (`PANVK_KBASE_IMPORT_SYNC=0`)**
  - Eliminated the **`89.18%` `__pi_dcache_clean_poc`** kernel cache-clean stall on Mali-G57 (`JM arch==9`) by disabling redundant whole-buffer `DMA_BUF_IOCTL_SYNC` inside `pntgpu` (which already syncs exact dirty spans in user space) and preferring uncached `HOST_COHERENT` GPU arenas.
  - Boosts real 3D gameplay on **Helio G200-Ultra / Mali-G57 MC2** from `32–56 FPS` to **`117.5 FPS`** (120 Hz AMOLED cap) while cutting `pntgpu` CPU load from **`100%` down to `13%`**.
- **Built-in Custom Vulkan Driver Importer**
  - Import any **Adrenotools `.zip`** or ARM64 **`.so`** Vulkan driver (`PanVK Zenith`, `FristOneRR`, `Parsnip`, `Turnip`) straight from **Menu → Vulkan Driver**.
  - Looking for ready-to-use Mali drivers? Grab **[OintPanVK](https://github.com/ervinnasiri-99/OintPanVK/releases/latest)** (also compatible with Winlator Cmod/Ludashi, RPCSX/ARMSX3 PS3, Eden, Dolphin, Vita3K+, and PPSSPP).
- **Live Performance HUD**
  - Non-interactive corner overlay displaying real-time **FPS**, **frame time (ms)**, **desktop resolution**, **active Vulkan driver**, **RAM usage**, and **device temperature**.
- **Dual-Mode On-Screen Gamepad**
  - One-tap **Gamepad** tile on the front page with a live bottom-bar toggle between **Xbox (XInput)** and **PC (WASD + 60 Hz Mouse Look)** modes.
- **Per-Game Profiles & Quick Resolution Presets**
  - Built-in **720p Balanced (`1280×720`)** and **540p Max FPS (`960×540`)** presets plus a **Game Profiles** manager for per-game resolution, Vulkan driver, gamepad mode, HUD, and safe environment variables.
- **Quick Shortcuts Bar**
  - One-tap **`Alt+Tab`**, **`F11`**, **`TaskMgr` (`Ctrl+Shift+Esc`)**, **`Alt+F4`**, and **`HUD`** toggle right on the first menu page.
- **Latin Soft-Keyboard IME Fix**
  - Fixes Gboard / Xiaomi Keyboard word-prefix duplication on Windows text fields (`TYPE_TEXT_VARIATION_VISIBLE_PASSWORD` for non-CJK IMEs).
- **Full Upstream PocketNT Graphics Stack**
  - Direct3D 9 / 11, OpenGL 4.3, Vulkan 1.3 (`pntvk`), zero-copy `AHardwareBuffer` (`DirectFrame`), and Mali BC1→ASTC texture acceleration.

---

## Verified Benchmarks (Redmi Note 15 Pro 4G — Helio G200-Ultra / Mali-G57 MC2, Android 16)

| Workload | Driver / Config | FPS | Notes |
| :--- | :--- | :---: | :--- |
| **Amarillo's Butt Slapper** (3D + Steam) | PanVK Zenith v27.0.0 *(before fix)* | `32–56 FPS` | `pntgpu` 100% CPU, `89.18%` `__pi_dcache_clean_poc` |
| **Amarillo's Butt Slapper** (3D + Steam) | **OintNT v1.0 + PanVK Zenith v27.0.0** | **`117.5 FPS`** | `pntgpu` 13% CPU, **`0.00%`** `dcache_clean`, 120 Hz cap |
| **SuperTuxKart 1.5** (1280×720, Vulkan) | **OintNT v1.0 + PanVK Zenith v27.0.0** | **`105.25 FPS`** | Fastest driver tested (`0%` `dcache_clean`) |
| **SuperTuxKart 1.5** (1280×720, Vulkan) | Stock Mali (`v1.r54p1`) | `77.74 FPS` | High CPU texture decode overhead (`decode_bc123`) |

---

## Quick Start

1. Download **`OintNT-v1.0.0-arm64.apk`** from **[Releases](https://github.com/ervinnasiri-99/OintNT/releases/latest)** and install it on your Android 10+ ARM64 device.
2. *(Recommended for MediaTek / Mali)* Download **[OintPanVK-Zenith-v27.0.0-Adrenotools.zip](https://github.com/ervinnasiri-99/OintPanVK/releases/latest)**, open **OintNT → Menu → Vulkan Driver → Import**, select the `.zip`, and restart the session.
3. Open **Menu → Game Profiles** or **Display** to pick `720p Balanced` or `540p Max FPS`, toggle **HUD** from the Quick Shortcuts bar, and launch your Windows games!

> **MediaTek `mt6789` / Mali-G57 Safety Note:** Never force `POCKETNT_GPU_MEMORY=imported` on `mali_kbase_mt6789_a16w_jm.ko` — it can trigger a kernel panic. OintNT automatically blocks this unsafe override in Game Profiles.

---

## Credits & License

- **OintNT** is licensed under **GPL-3.0** (see [`LICENSE`](LICENSE) and [`ADDITIONAL-TERMS.md`](ADDITIONAL-TERMS.md)).
- Based on **[PocketNT](https://github.com/everettjf/PocketNT)** by **everettjf** — all core NT kernel, graphics translation, and Windows integration credit belongs to upstream PocketNT.
- Custom Mali Vulkan support powered by **[Mesa 3D PanVK](https://docs.mesa3d.org/drivers/panfrost.html)** and **[zenithblue-oss/panvk-kbase-android](https://github.com/zenithblue-oss/panvk-kbase-android)**.
