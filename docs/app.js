(() => {
  const nav = document.getElementById("top-nav");
  const mockWin = document.getElementById("mock-window");
  const themeBtn = document.getElementById("mock-theme-toggle");
  const resSelect = document.getElementById("mock-res");
  const resInput = document.getElementById("mock-res-input");
  const btn4x3On = document.getElementById("mock-4x3-on");
  const btn4x3Off = document.getElementById("mock-4x3-off");
  const status43 = document.getElementById("mock-43-status");
  const info43 = document.getElementById("mock-43-info");
  const applyBtn = document.getElementById("mock-apply-btn");
  const refreshBtn = document.getElementById("mock-refresh-btn");
  const playBtn = document.getElementById("mock-play-btn");
  const fsSelect = document.getElementById("mock-fs");
  const vramSelect = document.getElementById("mock-vram");
  const logEl = document.getElementById("mock-log");
  const cards = Array.from(document.querySelectorAll(".mock-card"));
  const dots = Array.from(document.querySelectorAll(".page-dot"));
  const sections = Array.from(document.querySelectorAll("main section[id]"));
  const faqItems = Array.from(document.querySelectorAll(".faq-item"));

  let selectedProfile = "potato";
  let stretch4x3 = false;

  const getAuto4x3Res = () => {
    const sw = (window.screen && window.screen.width) ? window.screen.width : 1920;
    const sh = (window.screen && window.screen.height) ? window.screen.height : 1080;
    const h = Math.max(480, Math.round(sh));
    const w = (Math.round((h * 4) / 3) + 1) & ~1;
    return { w, h, natW: Math.round(sw), natH: h };
  };

  if (info43) {
    const info = getAuto4x3Res();
    info43.textContent = `Auto: ${info.w}x${info.h} (from ${info.natW}x${info.natH})`;
  }

  const profileLogs = {
    potato: (res, fs, vram) =>
      `=== Apply Potato Max FPS ===\n` +
      `[ROB-OPT] OK: Power plan & AC PowrProf tuning applied.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [Potato 0.7x | Uncapped FPS, VSync Off, UI Blur & Grass Disabled | ${res} | VRAM: ${vram}]\n` +
      `[ROB-OPT] OK: Set Unity ${res} ${fs} + FSE Flip-Model flags.`,
    quality: (res, fs, vram) =>
      `=== Apply Max FPS (Full Quality) ===\n` +
      `[ROB-OPT] OK: 1.0x render scale, SMAA, Uncapped FPS & VSync Off applied.\n` +
      `[ROB-OPT] OK: Shadows, DOF, HBAO, SSR, UI blur & motion blur disabled.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [${res} | ${fs} | VRAM: ${vram}]`,
    competitive: (res, fs, vram) =>
      `=== Apply Competitive Max FPS ===\n` +
      `[ROB-OPT] OK: 1.0x scale, Uncapped FPS, VSync/Post-FX/Grass/UI Blur disabled.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [Competitive | ${res} | ${fs} | VRAM: ${vram}]`,
    boost: () =>
      `=== Apply System FPS Boost (UAC) ===\n` +
      `[ROB-ADMIN] OK: Set kernel IFEO High CPU (3) + High I/O (3) for ROB RUN.exe.\n` +
      `[ROB-ADMIN] OK: Win32PrioritySeparation=0x26, HAGS (HwSchMode=2) & sub-ms timers.\n` +
      `[ROB-ADMIN] OK: MMCSS Games & CPU PowerThrottlingOff=1 applied (zero network edits).`,
    revert: () =>
      `=== Revert All Settings ===\n` +
      `[ROB-OPT] OK: Restored settings_*.dat, Power Plan, Display Scaling & HKCU flags.\n` +
      `[ROB-ADMIN] OK: Restored HKLM scheduler, GPU, MMCSS & Power Throttling.`
  };

  // Sticky navbar background on scroll + active section dot
  const updateScroll = () => {
    if (window.scrollY > 24) {
      nav.classList.add("nav-solid");
    } else {
      nav.classList.remove("nav-solid");
    }

    const mid = window.scrollY + window.innerHeight * 0.42;
    let currentId = sections[0]?.id || "hero";
    for (const sec of sections) {
      if (sec.offsetTop <= mid) currentId = sec.id;
    }
    dots.forEach((d) => {
      d.classList.toggle("active", d.dataset.section === currentId);
    });
  };

  window.addEventListener("scroll", updateScroll, { passive: true });
  updateScroll();

  // Interactive Mockup Controls
  themeBtn.addEventListener("click", () => {
    const next = mockWin.dataset.theme === "dark" ? "light" : "dark";
    mockWin.dataset.theme = next;
    themeBtn.textContent = next === "dark" ? "Light" : "Dark";
  });

  const render4x3Ui = (enabled) => {
    stretch4x3 = enabled;
    if (btn4x3On) btn4x3On.classList.toggle("active", enabled);
    if (btn4x3Off) btn4x3Off.classList.toggle("active", !enabled);
    if (status43) {
      status43.textContent = enabled ? "4:3 ON" : "NATIVE";
      status43.classList.toggle("on", enabled);
    }
    if (playBtn) playBtn.textContent = enabled ? "Play 4:3" : "Play ROB RUN";
  };

  resSelect.addEventListener("change", () => {
    resInput.value = resSelect.value;
  });

  if (btn4x3On) {
    btn4x3On.addEventListener("click", () => {
      const info = getAuto4x3Res();
      render4x3Ui(true);
      logEl.textContent =
        `=== Apply 4:3 Stretched (ON) ===\n` +
        `[4:3] Auto-detected monitor ${info.natW}x${info.natH} -> ${info.w}x${info.h}\n` +
        `[ROB-OPT] OK: Active display switched to ${info.w}x${info.h} Stretched (DMDFO_STRETCH, no black bars).\n` +
        `[4:3] OK: Updated resolution in settings_*.dat & Unity registry.`;
    });
  }

  if (btn4x3Off) {
    btn4x3Off.addEventListener("click", () => {
      const info = getAuto4x3Res();
      render4x3Ui(false);
      logEl.textContent =
        `=== Turn 4:3 Stretched (OFF) ===\n` +
        `[ROB-OPT] OK: Restored native display mode (${info.natW}x${info.natH}).\n` +
        `[4:3] OK: 4:3 Stretched is OFF (FPS optimizations kept intact).`;
    });
  }

  if (playBtn) {
    playBtn.addEventListener("click", () => {
      logEl.textContent = stretch4x3
        ? "[UI] Launching ROB RUN in 4:3 Stretched (native resolution auto-restores on exit)."
        : "[UI] Launching ROB RUN via Steam...";
    });
  }

  cards.forEach((btn) => {
    btn.addEventListener("click", () => {
      cards.forEach((c) => c.classList.remove("active"));
      btn.classList.add("active");
      selectedProfile = btn.dataset.profile || "potato";
    });
  });

  applyBtn.addEventListener("click", () => {
    const rawRes = resInput.value.trim() || "Auto";
    const info = getAuto4x3Res();
    const res = rawRes.toLowerCase() === "auto"
      ? (stretch4x3 ? `${info.w}x${info.h}` : `${info.natW}x${info.natH}`)
      : rawRes;
    const fs = fsSelect.value === "Exclusive" ? "Exclusive Fullscreen" : "Borderless Fullscreen";
    const vram = vramSelect.value;
    const fn = profileLogs[selectedProfile] || profileLogs.potato;
    logEl.textContent = fn(res, fs, vram);
  });

  refreshBtn.addEventListener("click", () => {
    logEl.textContent =
      "[UI] Refreshed status: ROB RUN & Steam closed (READY).\n" +
      "[UI] Detected GPU via DXGI · Steam library ready.";
  });

  // FAQ Accordion
  faqItems.forEach((item) => {
    const btn = item.querySelector(".faq-q");
    btn.addEventListener("click", () => {
      const wasOpen = item.classList.contains("open");
      faqItems.forEach((i) => i.classList.remove("open"));
      if (!wasOpen) item.classList.add("open");
    });
  });

  // Live Telemetry: Visits, Downloads, and Active Watching Count
  const visitsEl = document.getElementById("stat-visits");
  const downloadsEl = document.getElementById("stat-downloads");
  const watchingEl = document.getElementById("stat-watching");
  const fmtNum = (n) => new Intl.NumberFormat().format(Math.max(0, Math.floor(n)));

  const readJsonStorage = (store, key) => {
    try {
      const raw = store.getItem(key);
      return raw ? JSON.parse(raw) : null;
    } catch {
      return null;
    }
  };

  const writeJsonStorage = (store, key, val) => {
    try {
      store.setItem(key, JSON.stringify(val));
    } catch {
      // Ignore storage quota/privacy mode failures
    }
  };

  const initVisitCounter = async () => {
    if (!visitsEl) return;
    const NS = "robruntuner.online";
    const KEY = "visits";
    const CACHE_KEY = "robopt_visits_cache";
    const SESSION_KEY = "robopt_visit_counted";

    const cached = readJsonStorage(localStorage, CACHE_KEY);
    if (cached && typeof cached.value === "number") {
      visitsEl.textContent = fmtNum(cached.value);
    }

    const isLocalPreview =
      location.protocol === "file:" ||
      location.hostname === "localhost" ||
      location.hostname === "127.0.0.1";

    let counted = false;
    try {
      counted = sessionStorage.getItem(SESSION_KEY) === "1";
    } catch {
      counted = false;
    }

    const fetchCounter = async (action) => {
      const res = await fetch(`https://abacus.jasoncameron.dev/${action}/${NS}/${KEY}`, {
        cache: "no-store"
      });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (typeof data.value !== "number") throw new Error("Invalid counter payload");
      return data.value;
    };

    try {
      let val;
      if (isLocalPreview || counted) {
        try {
          val = await fetchCounter("get");
        } catch {
          val = isLocalPreview ? 0 : await fetchCounter("hit");
        }
      } else {
        val = await fetchCounter("hit");
        try {
          sessionStorage.setItem(SESSION_KEY, "1");
        } catch {
          // Ignore sessionStorage restrictions
        }
      }
      visitsEl.textContent = fmtNum(val);
      writeJsonStorage(localStorage, CACHE_KEY, { value: val, ts: Date.now() });
    } catch {
      // Keep cached value or fallback dash
    }
  };

  const initDownloadCounter = async () => {
    if (!downloadsEl) return;
    const CACHE_KEY = "robopt_downloads_cache";
    const CACHE_TTL_MS = 3 * 60 * 1000;
    const REPO = "Reggarfgod/rob-run-optimizer";

    let currentCount = null;
    const cached = readJsonStorage(localStorage, CACHE_KEY);
    if (cached && typeof cached.value === "number") {
      currentCount = cached.value;
      downloadsEl.textContent = fmtNum(currentCount);
    }

    const applyCount = (val) => {
      currentCount = val;
      downloadsEl.textContent = fmtNum(val);
      writeJsonStorage(localStorage, CACHE_KEY, { value: val, ts: Date.now() });
    };

    document.querySelectorAll('a[href$="RobRunOptimizer.exe"]').forEach((link) => {
      link.addEventListener("click", () => {
        if (typeof currentCount === "number") {
          applyCount(currentCount + 1);
        }
      });
    });

    if (cached && typeof cached.value === "number" && Date.now() - cached.ts < CACHE_TTL_MS) {
      return;
    }

    try {
      const res = await fetch(`https://api.github.com/repos/${REPO}/releases?per_page=100`, {
        headers: { Accept: "application/vnd.github+json" }
      });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const releases = await res.json();
      if (!Array.isArray(releases)) throw new Error("Invalid releases payload");

      const total = releases.reduce((sum, rel) => {
        const assets = Array.isArray(rel.assets) ? rel.assets : [];
        return sum + assets.reduce((aSum, asset) => aSum + (Number(asset.download_count) || 0), 0);
      }, 0);
      applyCount(total);
    } catch {
      // Keep cached value or fallback dash
    }
  };

  const initWatchingCounter = () => {
    if (!watchingEl || typeof WebSocket === "undefined") return;

    const BROKERS = [
      "wss://broker.emqx.io:8084/mqtt",
      "wss://broker.hivemq.com:8884/mqtt"
    ];
    const TOPIC = "robruntuner/online/presence/v1";
    const PEER_TTL_MS = 35000;
    const HEARTBEAT_MS = 12000;
    const PING_MS = 20000;
    const clientId = `rob_${Math.random().toString(36).slice(2, 10)}`;

    const peers = new Map([[clientId, Date.now()]]);
    const enc = new TextEncoder();
    const dec = new TextDecoder();

    const encodeLen = (n) => {
      const out = [];
      do {
        let d = n % 128;
        n = Math.floor(n / 128);
        if (n > 0) d |= 128;
        out.push(d);
      } while (n > 0);
      return out;
    };

    const strBytes = (s) => {
      const e = enc.encode(s);
      return [e.length >> 8, e.length & 255, ...e];
    };

    const pktConnect = (id) => {
      const rem = [0, 4, 77, 81, 84, 84, 4, 2, 0, 30, ...strBytes(id)];
      return new Uint8Array([0x10, ...encodeLen(rem.length), ...rem]);
    };

    const pktSub = (mid, topic) => {
      const rem = [mid >> 8, mid & 255, ...strBytes(topic), 0];
      return new Uint8Array([0x82, ...encodeLen(rem.length), ...rem]);
    };

    const pktPub = (topic, payload) => {
      const rem = [...strBytes(topic), ...enc.encode(payload)];
      return new Uint8Array([0x30, ...encodeLen(rem.length), ...rem]);
    };

    const pktPing = new Uint8Array([0xc0, 0x00]);

    const renderPeers = () => {
      const now = Date.now();
      peers.set(clientId, now);
      for (const [id, ts] of peers.entries()) {
        if (id !== clientId && now - ts > PEER_TTL_MS) {
          peers.delete(id);
        }
      }
      watchingEl.textContent = fmtNum(Math.max(1, peers.size));
    };

    let ws = null;
    let hbTimer = null;
    let pingTimer = null;
    let brokerIdx = 0;
    let retryDelay = 3000;
    let closedByPage = false;

    const sendPresence = (type) => {
      if (ws && ws.readyState === WebSocket.OPEN) {
        ws.send(pktPub(TOPIC, JSON.stringify({ id: clientId, t: type })));
      }
    };

    const clearTimers = () => {
      if (hbTimer) clearInterval(hbTimer);
      if (pingTimer) clearInterval(pingTimer);
      hbTimer = null;
      pingTimer = null;
    };

    const handleFrame = (buf) => {
      let pos = 0;
      while (pos < buf.length) {
        const header = buf[pos++];
        const type = header >> 4;
        let remLen = 0;
        let mult = 1;
        let b = 0;
        do {
          if (pos >= buf.length) return;
          b = buf[pos++];
          remLen += (b & 127) * mult;
          mult *= 128;
        } while (b & 128);

        const pktEnd = pos + remLen;
        if (pktEnd > buf.length) return;

        if (type === 2) {
          ws.send(pktSub(1, TOPIC));
        } else if (type === 9) {
          sendPresence("hi");
          clearTimers();
          hbTimer = setInterval(() => sendPresence("hb"), HEARTBEAT_MS);
          pingTimer = setInterval(() => {
            if (ws && ws.readyState === WebSocket.OPEN) ws.send(pktPing);
          }, PING_MS);
        } else if (type === 3 && pos + 2 <= pktEnd) {
          const topicLen = (buf[pos] << 8) | buf[pos + 1];
          let payStart = pos + 2 + topicLen;
          const topic = dec.decode(buf.subarray(pos + 2, pos + 2 + topicLen));
          const qos = (header >> 1) & 3;
          if (qos > 0) payStart += 2;

          if (topic === TOPIC && payStart <= pktEnd) {
            try {
              const msg = JSON.parse(dec.decode(buf.subarray(payStart, pktEnd)));
              if (msg && typeof msg.id === "string" && msg.id.length <= 32) {
                if (msg.t === "bye") {
                  if (msg.id !== clientId) peers.delete(msg.id);
                } else {
                  peers.set(msg.id, Date.now());
                  if (msg.t === "hi" && msg.id !== clientId) {
                    setTimeout(() => sendPresence("ack"), 60 + Math.random() * 180);
                  }
                }
                renderPeers();
              }
            } catch {
              // Ignore malformed presence messages
            }
          }
        }
        pos = pktEnd;
      }
    };

    const connect = () => {
      if (closedByPage) return;
      const url = BROKERS[brokerIdx % BROKERS.length];
      try {
        ws = new WebSocket(url, "mqtt");
      } catch {
        return;
      }
      ws.binaryType = "arraybuffer";

      ws.onopen = () => {
        retryDelay = 3000;
        ws.send(pktConnect(clientId));
      };

      ws.onmessage = (ev) => {
        if (ev.data instanceof ArrayBuffer) {
          handleFrame(new Uint8Array(ev.data));
        }
      };

      ws.onerror = () => {
        // Closed handler handles failover
      };

      ws.onclose = () => {
        clearTimers();
        if (!closedByPage) {
          brokerIdx += 1;
          setTimeout(connect, retryDelay);
          retryDelay = Math.min(30000, retryDelay * 2);
        }
      };
    };

    setInterval(renderPeers, 5000);
    window.addEventListener("pagehide", () => {
      closedByPage = true;
      sendPresence("bye");
      clearTimers();
      if (ws && ws.readyState === WebSocket.OPEN) {
        ws.close();
      }
    });

    renderPeers();
    connect();
  };

  initVisitCounter();
  initDownloadCounter();
  initWatchingCounter();
})();
