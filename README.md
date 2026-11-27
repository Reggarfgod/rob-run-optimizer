# RobOpt — ROB RUN Native C++ FPS & Latency Optimizer

[![Build Windows Binary](https://github.com/Reggarf/rob-run-optimizer/actions/workflows/build.yml/badge.svg)](https://github.com/Reggarf/rob-run-optimizer/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%2F11-0078D6)
![Language](https://img.shields.io/badge/C%2B%2B-17%20%2B%20Win32%2FGDI%2B-f34b7d)

A lightweight, **zero-dependency native C++17 + Win32/GDI+** optimizer for **ROB RUN** (Steam App ID `4262460`, Unity 6 IL2CPP DirectX 11, `EasyAntiCheat_EOS`).

> **100% Easy Anti-Cheat Safe** — Zero game binaries or `ROB RUN_Data` files are touched. Everything is a **one-time optimization** (nothing runs in the background or on every Steam launch), and every change can be cleanly reverted in one click.

---

## Features

- **Universal Hardware & Steam Auto-Detection:** Discovers Steam install paths (`HKCU` / `HKLM`), all `libraryfolders.vdf` libraries, `appmanifest_4262460.acf`, `LocalLow\Kefir\ROB RUN\settings`, native display resolution (`EnumDisplaySettingsW`), and dedicated GPU VRAM (`DXGI`).
- **One-Time Optimization Profiles:**
  - **Potato Max FPS** — `0.8x` render scale, AA off, shadows/lights/DOF/HBAO/SSR/motion blur/HDR off, minimum grass/water, `0.6` LOD bias, `mipmap limit 2`, automatic VRAM streaming budget.
  - **Competitive FPS** — `1.0x` native render scale with all heavy post-processing/shadows disabled for maximum visibility and frame stability.
- **Display & Windows Game Tweaks:**
  - Exclusive Fullscreen (`0`) or Borderless Window selection + custom resolution input (`Auto`, `1920x1080`, `2560x1440`, `1600x900`, `1280x720`, `1440x1080`, or custom `WxH`).
  - Assigns High-Performance dedicated GPU (`GpuPreference=2;`) without forcing `SwapEffectUpgradeEnable=1;`.
  - Switches active Windows Power Plan to Ultimate / High Performance (`powrprof.dll`).
  - Enables Windows Game Mode and suppresses Game Bar startup overlay popups.
  - Automatically cleans up any legacy per-launch hooks from Steam `localconfig.vdf`.
- **Network & System Latency Tweaks (Admin UAC):**
  - Disables TCP Nagle & Delayed ACKs (`TcpAckFrequency=1`, `TCPNoDelay=1`, `TcpDelAckTicks=0`) + `netsh` TCP tuning.
  - Applies zero-throttling NIC driver settings (`*EEE`, `EnableGreenEthernet`, `PowerSavingMode`, `GigaLite`, `*InterruptModeration`, `*FlowControl`, `*LsoV2IPv4/6`, `*TransmitBuffers >= 512`) via Win32 `SetupAPI` & `IPHelper`.
  - Enables Hardware-Accelerated GPU Scheduling (`HwSchMode=2`), MMCSS `Games` high priority, `NetworkThrottlingIndex=0xFFFFFFFF`, and kernel IFEO priority (`CpuPriorityClass=3`, `IoPriority=3`) for `ROB RUN.exe`.
- **Full One-Click Revert (`Revert All`):** Restores every modified game config, Steam `localconfig.vdf`, power plan, registry entry, NIC property, and kernel priority from `backups/`.
- **Modern Dark / Light GUI:** Hardware-friendly double-buffered Win32 + GDI+ interface (`DWMWA_USE_IMMERSIVE_DARK_MODE`).

---

## Usage

### GUI Mode
1. Download or run `RobRunOptimizer.exe`.
2. If **ROB RUN** or **Steam** is open, click **Close Game & Steam** in the **SYSTEM & LATENCY** panel (or close them manually).
3. Select **Potato Max FPS** or **Competitive FPS**, optionally pick a **Custom Resolution**, **Fullscreen** mode, or **VRAM Budget**, and click **Apply**.
4. *(Optional)* Select **Network Latency** and click **Apply** to elevate via UAC and apply NIC/TCP/MMCSS/HAGS/IFEO tweaks.
5. To undo everything at any time, select **Revert All** -> **Apply** (or click **Revert** in the footer).

### CLI Shortcuts
```bat
RobRunOptimizer.exe /potato
RobRunOptimizer.exe /competitive
RobRunOptimizer.exe /admin
RobRunOptimizer.exe /restore
```

---

## Project Structure

```text
├── cpp/
│   ├── app_icon.ico        # Multi-resolution RobOpt Windows icon (16..256px)
│   ├── CMakeLists.txt      # CMake build definition
│   ├── main.cpp            # Win32 + GDI+ GUI, DPI awareness, CLI & UAC worker entry
│   ├── optimizer_core.hpp  # Optimization profiles, DXGI/Power/NIC/TCP/IFEO & revert engine
│   ├── resource.rc         # Windows icon resource definition
│   ├── win_utils.hpp       # Win32 registry, process snapshot, Steam VDF, DXGI helpers
│   └── json_mini.hpp       # Order-preserving C++17 JSON parser/serializer
├── .github/workflows/
│   └── build.yml           # CI build workflow (MinGW-w64 static binary)
├── LICENSE
└── README.md
```

---

## Building from Source (C++17)

### MinGW-w64 (GCC / WinLibs UCRT)
```bat
windres cpp/resource.rc -O coff -o resource.o
g++ -std=c++17 -O2 -Wall -Wextra -mwindows -municode -static -static-libgcc -static-libstdc++ cpp/main.cpp resource.o -o RobRunOptimizer.exe -lgdiplus -ldwmapi -ldxgi -lpowrprof -liphlpapi -lsetupapi -lole32 -lshell32 -lcomctl32 -lgdi32 -luser32 -ladvapi32 -luuid -lws2_32
```

### CMake (MinGW Makefiles / Ninja)
```bat
cmake -S cpp -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

---

## Extra Latency Tips

1. **Test Direct Ethernet vs. VPN/Tunnel Tools:** If tunneling software (`NoPing`, etc.) shows higher ping or jitter, test direct wired Ethernet first.
2. **Pause Animated Wallpapers & Overlays:** Disable Wallpaper Engine (`wallpaper64.exe`) and heavy overlays (Discord/GeForce Experience) while playing.
3. **Mouse Polling Rate:** Lower ultra-high mouse polling rates (`4000–8000 Hz` down to `1000 Hz` or `500 Hz`) if rapid camera movement causes frame drops in Unity.
4. **GPU Control Panel:** Set **Low Latency Mode** (`On`/`Ultra`), **Power Management** (`Prefer maximum performance`), **VSync** (`Off`), and **Shader Cache Size** (`10 GB` or `Unlimited`).
