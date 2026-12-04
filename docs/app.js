(() => {
  const nav = document.getElementById("top-nav");
  const mockWin = document.getElementById("mock-window");
  const themeBtn = document.getElementById("mock-theme-toggle");
  const resSelect = document.getElementById("mock-res");
  const resInput = document.getElementById("mock-res-input");
  const applyBtn = document.getElementById("mock-apply-btn");
  const refreshBtn = document.getElementById("mock-refresh-btn");
  const fsSelect = document.getElementById("mock-fs");
  const vramSelect = document.getElementById("mock-vram");
  const logEl = document.getElementById("mock-log");
  const cards = Array.from(document.querySelectorAll(".mock-card"));
  const dots = Array.from(document.querySelectorAll(".page-dot"));
  const sections = Array.from(document.querySelectorAll("main section[id]"));
  const faqItems = Array.from(document.querySelectorAll(".faq-item"));

  let selectedProfile = "potato";

  const profileLogs = {
    potato: (res, fs, vram) =>
      `=== Apply Potato Max FPS ===\n` +
      `[ROB-OPT] OK: Power plan & AC PowrProf tuning applied.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [Potato | ${res} | VRAM: ${vram}]\n` +
      `[ROB-OPT] OK: Set Unity ${res} ${fs} + FSE Flip-Model flags.`,
    quality: (res, fs, vram) =>
      `=== Apply Max FPS (Full Quality) ===\n` +
      `[ROB-OPT] OK: 1.0x render scale, SMAA & mipmap limit 0 preserved.\n` +
      `[ROB-OPT] OK: Shadows, DOF, HBAO, SSR, motion blur & grass disabled.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [${res} | ${fs} | VRAM: ${vram}]`,
    competitive: (res, fs, vram) =>
      `=== Apply Competitive Max FPS ===\n` +
      `[ROB-OPT] OK: 1.0x native render scale, AA disabled, 0.8 LOD bias.\n` +
      `[ROB-OPT] OK: Updated settings_*.dat [Competitive | ${res} | ${fs} | VRAM: ${vram}]`,
    boost: () =>
      `=== Apply System & CPU Latency Boost (UAC) ===\n` +
      `[ROB-ADMIN] OK: Set kernel IFEO High CPU (3) + High I/O (3) for ROB RUN.exe.\n` +
      `[ROB-ADMIN] OK: Win32PrioritySeparation=0x26, HAGS (HwSchMode=2) & sub-ms timers.\n` +
      `[ROB-ADMIN] OK: MMCSS Games & CPU PowerThrottlingOff=1 applied (network untouched).`,
    revert: () =>
      `=== Revert All Settings ===\n` +
      `[ROB-OPT] OK: Restored settings_*.dat, Power Plan & HKCU flags.\n` +
      `[ROB-ADMIN] OK: Restored HKLM scheduler, GPU, MMCSS & legacy backups.`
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

  resSelect.addEventListener("change", () => {
    resInput.value = resSelect.value;
  });

  cards.forEach((btn) => {
    btn.addEventListener("click", () => {
      cards.forEach((c) => c.classList.remove("active"));
      btn.classList.add("active");
      selectedProfile = btn.dataset.profile || "potato";
    });
  });

  applyBtn.addEventListener("click", () => {
    const rawRes = resInput.value.trim() || "Auto";
    const res = rawRes.toLowerCase() === "auto" ? "1920x1080" : rawRes;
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
})();
