# RobOpt — ROB RUN FPS & Latency Optimizer

Boost FPS, remove stutters, and lower input delay in **ROB RUN** (and other Windows 10/11 PC games) with **one click**.

🌐 **Website:** https://reggarfgod.github.io/rob-run-optimizer/
⬇️ **Download App:** [**RobRunOptimizer.exe (v1.5.0)**](https://github.com/Reggarfgod/rob-run-optimizer/releases/latest/download/RobRunOptimizer.exe)
⚡ **Lower Game Ping:** [**Try NoPing**](https://nopi.ng/reggarf)

---

## Why Use RobOpt?

- **Higher, smoother FPS** — turns off heavy shadows, blur, and wasted background power limits.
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
| **Potato Max FPS** | Low-end PCs / Laptops | Maximum possible FPS with lower visual effects |
| **Max FPS Quality** | Most Players | High FPS with **zero blur** and full sharp textures |
| **Competitive FPS** | Clear Sightlines | Crisp native resolution with zero visual clutter |
| **System Boost** | All Games *(asks Admin)* | Tunes Windows CPU scheduling, GPU HAGS & sub-ms timers (leaves network untouched) |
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
