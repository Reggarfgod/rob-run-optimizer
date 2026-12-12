# RobOpt — ROB RUN Max FPS Optimizer

Boost FPS and remove stutters in **ROB RUN** (and other Windows 10/11 PC games) with **one click**—without touching any network or latency settings.

🌐 **Website:** https://robruntuner.online/
⬇️ **Download App:** [**RobRunOptimizer.exe (v1.7.0)**](https://github.com/Reggarfgod/rob-run-optimizer/releases/latest/download/RobRunOptimizer.exe)

---

## Why Use RobOpt?

- **Higher, smoother FPS** — disables shadows, grass, post-processing, UI blur, VSync &amp; hidden 60 FPS caps while keeping HUD crisp.
- **Auto 4:3 Stretched (Separate ON/OFF)** — standalone **4:3 ON** / **4:3 OFF** controls auto-calculate exact 4:3 resolution (`1080p → 1440x1080`, `1440p → 1920x1440`, `4K → 2880x2160`), switch active output with `DMDFO_STRETCH` + CCD stretched scaling for zero black bars, and restore native 16:9 anytime (or auto-restore when exiting ROB RUN).
- **100% Pure FPS (Zero Network Edits)** — never touches TCP, DNS, ping, or network adapters.
- **100% Safe & EAC Friendly** — never touches game files or runs in the background while you play.
- **Works on any PC** — auto-finds your Steam folder, graphics card, and monitor size automatically.
- **1-Click Undo** — saves a backup before changing anything so you can restore defaults anytime.

---

## How to Use (3 Easy Steps)

1. **Launch ROB RUN once and close it** *(only needed the first time so your settings file exists)*.
2. **Download and open [`RobRunOptimizer.exe`](https://github.com/Reggarfgod/rob-run-optimizer/releases/latest/download/RobRunOptimizer.exe).**
   - *If Windows shows "Windows protected your PC", click **More info → Run anyway** (normal for free open-source apps).*
3. Click **Close Game & Steam** if either is open, pick a mode below, and press **Apply**.

> Launch **ROB RUN** from Steam like normal — you don't need to keep RobOpt open!

---

## Which Mode Should I Pick?

| Mode | Best For | What It Does |
| :--- | :--- | :--- |
| **Potato Max FPS** | Low-end PCs / Max FPS | Maximum possible FPS: `0.6x` scale (selectable `0.5x–1.0x`), low LODs, VSync/FPS cap/shadows/grass/post-FX/HDR/UI blur off |
| **Max FPS Quality** | Most Players | High FPS with **zero blur**, full textures, HDR off, VSync off &amp; uncapped FPS |
| **Competitive FPS** | Clear Sightlines | Crisp `1.0x` scale with zero grass/post-FX/HDR/blur &amp; uncapped FPS |
| **4:3 ON / 4:3 OFF** *(separate)* | Stretched 4:3 | Independently apply/remove auto-computed 4:3 (`1440x1080`, `1920x1440`, etc.) anytime with zero black bars |
| **System Boost** | All Games *(asks Admin)* | Tunes CPU core unparking, EPP=0, scheduler (`0x26`), sub-ms timers, GPU HAGS, GameDVR policy &amp; Power Throttling (zero network edits) |
| **Revert All** | Undo Everything | Restores your original game and Windows settings |

---

## Will This Harm My PC or Get Me Banned?

- **No.** RobOpt never overclocks your hardware, never modifies game `.exe` or Easy Anti-Cheat files, and never stays running in memory.
- Want everything back to stock? Open RobOpt, select **Revert All**, and click **Apply**.

---

<details>
<summary>For Developers: Build from source (C++17)</summary>

See [CMakeLists.txt](CMakeLists.txt) and [src/](src/):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

</details>

[MIT License](LICENSE)
