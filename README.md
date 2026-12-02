# RobOpt — Universal ROB RUN Max FPS & Low-Latency Optimizer

[![Build Windows Binary](https://github.com/Reggarfgod/rob-run-optimizer/actions/workflows/build.yml/badge.svg)](https://github.com/Reggarfgod/rob-run-optimizer/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%2F11%20(64--bit)-0078D6)
![Language](https://img.shields.io/badge/C%2B%2B-17%20%2B%20Win32%2FGDI%2B-f34b7d)

A lightweight, **zero-dependency native C++17 + Win32/GDI+** FPS and latency optimizer for **ROB RUN** (Steam App ID `4262460`, Unity 6 `6000.3.x` IL2CPP DirectX 11, `EasyAntiCheat_EOS`).

Designed to run out-of-the-box on **any Windows 10/11 PC** — any Steam drive/library, any Steam account, any NVIDIA / AMD / Intel GPU, any Ethernet or Wi-Fi adapter, and any monitor resolution.

> **100% Easy Anti-Cheat Safe** — Zero game executables, DLLs, or `ROB RUN_Data` files are touched. Everything is a **one-time optimization** (nothing runs in the background or on every Steam launch), and every change is backed up so you can restore everything in one click.

---

## Features

- **Universal Auto-Detection (Zero Config):**
  - Automatically finds Steam across `HKCU` / `HKLM` / `Program Files`, parses `libraryfolders.vdf` & `appmanifest_4262460.acf`, and discovers all `settings_steam_4262460_*.dat` profiles in `%LocalAppDataLow%\Kefir\ROB RUN\settings`.
  - Detects GPU model & exact VRAM via **DXGI** (`NVIDIA`, `AMD`, `Intel`) and native monitor resolution + refresh rate (`16:9`, `21:9` Ultrawide, `4:3`, `4K`).
  - Stores user backups cleanly in `%LocalAppData%\RobOpt\backups` (never clutters your `Desktop` or `Downloads`; also supports portable `backups/` folders if already present).
- **One-Time Game Optimization Profiles (Updated for Latest ROB RUN Build):**
  - **Potato Max FPS** — `0.8x` render scale, AA disabled, shadows/additional lights/DOF/HBAO/SSR/HDR/motion blur/auto-exposure off, minimum grass & water, `0.6` LOD bias, `mipmap limit 2`, and automatic VRAM budget via **`streaming_mipmaps_memory_budget_v2`** (plus legacy v1 key compatibility).
  - **Max FPS (Full Quality)** — **Zero visual blur**: keeps `1.0x` native render scale, `SMAA` anti-aliasing, full-resolution textures (`mipmap limit 0`), and `1.0` LOD bias while disabling shadows, extra lights, grass, water, culling, and heavy post-FX + Windows/GPU optimizations.
  - **Competitive FPS** — `1.0x` native render scale, AA disabled, `0.8` LOD bias, and heavy post-FX/shadows disabled for maximum competitive clarity and frame pacing.
- **Display & Windows Game Optimizations:**
  - **Exclusive Fullscreen (`0`)** or **Borderless Window (`1`)** + per-app Fullscreen Optimizations flag (`DISABLEDXMAXIMIZEDWINDOWEDMODE` for `ROB RUN.exe` only when Exclusive is selected).
  - Assigns High-Performance GPU (`UserGpuPreferences`: `GpuPreference=2;`) for `ROB RUN.exe` and `start_protected_game.exe`.
  - Enables **Windows Game Mode**, configures DXGI Flip-Model / FSE behavior (`GameDVR_FSEBehaviorMode=2`, `GameDVR_HonorUserFSEBehaviorMode=1`, `GameDVR_DXGIHonorFSEWindowsCompatible=1`), disables **Windows Game DVR** (`AppCaptureEnabled=0`, `GameDVR_Enabled=0`) & background UWP apps (`GlobalUserDisabled=1`).
  - Activates **Ultimate / High Performance** power plan (gracefully handles Windows 11 Modern Standby `S0` laptops) and tunes AC power sub-settings via `PowrProf.dll` (**USB Selective Suspend = Off**, **PCIe Link State ASPM = Off**, **CPU Min State = 100%**).
  - Cleans up any legacy per-launch hooks from Steam `localconfig.vdf`.
- **System & Net Boost (Global for ROB RUN + ALL Games, Admin UAC):**
  - **Global CPU, Timer & GPU Scheduling:** Sets foreground scheduler boost (`Win32PrioritySeparation=0x26`), enables **Windows 11 Sub-ms Timer Precision** (`GlobalTimerResolutionRequests=1`), enables Hardware-Accelerated GPU Scheduling (`HwSchMode=2`), disables **Windows Power Throttling** (`PowerThrottlingOff=1`), removes the **20% QoS packet reserve** (`NonBestEffortLimit=0`), optimizes MMCSS `Games` (`GPU Priority=8`, `Priority=6`, `Clock Rate=10000`, `Background Only=False`), and sets kernel IFEO `High` CPU & I/O priority for `ROB RUN.exe`.
  - **TCP/IP & NIC Tuning:** Disables TCP Nagle & Delayed ACKs (`TcpAckFrequency=1`, `TCPNoDelay=1`, `TcpDelAckTicks=0`), tunes `netsh int tcp` global parameters (backed up before change), and applies zero-throttling NIC properties (`*EEE`, `AdvancedEEE`, `EEELinkAdvertisement`, `EnableGreenEthernet`, `PowerSavingMode`, `*NicAutoPowerSaver`, `*IdleInS0ix`, `GigaLite`, `*InterruptModeration`, `*FlowControl`, `*LsoV2IPv4/6`, `*TransmitBuffers` / `*ReceiveBuffers >= 512`) on active Ethernet/Wi-Fi adapters via `SetupAPI` & `IPHelper`.
- **Full One-Click Revert (`Revert All`):**
  - Restores every game config `.dat`, Steam VDF, power plan, Windows GPU/GameDVR/AppCompat/Unity registry entry, `netsh` TCP config, NIC driver properties, Power Throttling, QoS, and IFEO key cleanly.

---

## Download & Usage (For Players)

1. Download **`RobRunOptimizer.exe`** from your site or [GitHub Releases](https://github.com/Reggarfgod/rob-run-optimizer/releases).
2. *(Important: Launch **ROB RUN** at least once and close it first so Steam creates your initial settings file.)*
3. Double-click **`RobRunOptimizer.exe`**.
   > *Windows SmartScreen Note:* Because this is an open-source indie C++ utility without an expensive EV code-signing certificate, Windows may show *"Windows protected your PC"*. Click **More info → Run anyway**, or compile directly from the open source code below.
4. Click **Close Game & Steam** if either is running (`STATUS` turns green **`READY`**).
5. Choose **Potato Max FPS** (absolute max FPS), **Max FPS Quality** (high FPS with zero quality/blur loss), or **Competitive FPS** and click **Apply**.
6. *(Optional)* Select **System & Net Boost** and click **Apply** (accept the UAC prompt) for global CPU/timer/GPU/NIC tweaks across ROB RUN and all games.
7. Launch ROB RUN normally from Steam — nothing runs in the background!
8. To undo everything at any time, select **Revert All → Apply** (or click **Revert** in the footer).

### CLI Shortcuts
```bat
RobRunOptimizer.exe /potato
RobRunOptimizer.exe /fullquality
RobRunOptimizer.exe /competitive
RobRunOptimizer.exe /admin
RobRunOptimizer.exe /restore
```

---

## Project Structure

```text
├── CMakeLists.txt                       # Root CMake build definition
├── src/
│   ├── main.cpp                         # Entry point: DPI awareness, UAC worker & CLI routing
│   ├── common/
│   │   ├── json_mini.hpp / .cpp         # Order-preserving C++17 JSON parser/serializer
│   │   └── win_utils.hpp / .cpp         # Win32 registry, process snapshot, Steam VDF, DXGI helpers
│   ├── optimizer/
│   │   ├── profiles.hpp                 # Profile enum, UserOptions & registry key constants
│   │   ├── power_manager.hpp / .cpp     # Power plan activation & AC PowrProf.dll tuning
│   │   ├── game_optimizer.hpp / .cpp    # Game config (.dat), GPU/GameDVR/FSE/UWP & backups
│   │   ├── system_network.hpp / .cpp    # Global HKLM/CPU/Timer/MMCSS/QoS/TCP/NIC & UAC worker
│   │   └── restore_manager.hpp / .cpp   # System summary & full one-click revert engine
│   ├── ui/
│   │   ├── theme.hpp                    # Dark/Light theme palettes & GDI+ vector logo helpers
│   │   └── main_window.hpp / .cpp       # Frameless Win32 + GDI+ GUI & async task runner
│   └── resources/
│       ├── app_icon.ico                 # Multi-resolution RobOpt Windows icon (16..256px)
│       └── resource.rc                  # Windows icon resource definition
├── .github/workflows/
│   └── build.yml                        # CI build workflow (MinGW-w64 static binary)
├── LICENSE
└── README.md
```

---

## Building from Source (C++17)

### CMake (MinGW-w64 / Ninja)
```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Direct MinGW-w64 (GCC / WinLibs UCRT)
```bat
windres src/resources/resource.rc -O coff -o resource.o
g++ -std=c++17 -O2 -Wall -Wextra -Isrc -DUNICODE -D_UNICODE -mwindows -municode -static -static-libgcc -static-libstdc++ src/main.cpp src/common/json_mini.cpp src/common/win_utils.cpp src/optimizer/power_manager.cpp src/optimizer/game_optimizer.cpp src/optimizer/system_network.cpp src/optimizer/restore_manager.cpp src/ui/main_window.cpp resource.o -o RobRunOptimizer.exe -lgdiplus -ldwmapi -ldxgi -lpowrprof -liphlpapi -lsetupapi -lole32 -lshell32 -lcomctl32 -lgdi32 -luser32 -ladvapi32 -luuid -lws2_32
```

---

## Extra FPS & Latency Tips

1. **Mouse Polling Rate:** Lower ultra-high polling rates (`4000–8000 Hz` down to `1000 Hz` or `500 Hz`) if turning the camera causes FPS drops in Unity.
2. **Pause Animated Wallpapers & Overlays:** Disable Wallpaper Engine or heavy overlays (Discord / GeForce Experience) while playing.
3. **Test Direct Ethernet vs. Tunneling Tools:** Try wired Ethernet without VPN/tunnel apps (`NoPing`, etc.) to compare baseline ping & jitter.
4. **GPU Control Panel (NVIDIA / AMD):** Enable **Low Latency Mode = Ultra** (NVIDIA) or **Radeon Anti-Lag** (AMD), set **Power Management = Prefer Maximum Performance**, and set **VSync = Off**.
