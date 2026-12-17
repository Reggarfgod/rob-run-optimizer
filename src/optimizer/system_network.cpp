#include "optimizer/system_network.hpp"

#include "common/json_mini.hpp"

namespace robopt {

namespace j = json_mini;

void apply_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log) {
    fs::path backup_dir = backup_root / "backups";
    std::error_code ec;
    fs::create_directories(backup_dir, ec);

    fs::path admin_bak = backup_dir / "admin_reg_backup.json";
    if (!fs::exists(admin_bak, ec)) {
        j::Value snap = j::Value::make_object();
        DWORD d = 0;
        std::wstring ws;
        snap.set("HwSchMode", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGpuSchedPath, L"HwSchMode", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("SystemResponsiveness", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"SystemResponsiveness", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_GpuPriority", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"GPU Priority", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_Priority", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Priority", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_SchedulingCategory", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Scheduling Category", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_SfioPriority", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"SFIO Priority", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_BackgroundOnly", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Background Only", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_ClockRate", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Clock Rate", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_LatencySensitive", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Latency Sensitive", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Win32PrioritySeparation", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("GlobalTimerResolutionRequests", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("DisablePagingExecutive", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kMemMgmtPath, L"DisablePagingExecutive", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("PowerThrottlingOff", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("AllowGameDVR", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGameDvrPolicyPath, L"AllowGameDVR", d) ? j::Value::make_int(d) : j::Value::make_null());
        winu::write_file_bytes(admin_bak, j::dump(snap, true));
        log("[ROB-ADMIN] Saved HKLM backup.");
    }

    // 1. IFEO High CPU, I/O & Page Priority
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kIfeoPerfPath, L"CpuPriorityClass", 3);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kIfeoPerfPath, L"IoPriority", 3);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kIfeoPerfPath, L"PagePriority", 5);
    log("[ROB-ADMIN] OK: Set kernel IFEO High CPU (3), High I/O (3) & Page (5) priority for ROB RUN.exe.");

    // 2. Hardware-Accelerated GPU Scheduling
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGpuSchedPath, L"HwSchMode", 2);
    log("[ROB-ADMIN] OK: Enabled Hardware-Accelerated GPU Scheduling (HwSchMode=2, reboot to apply).");

    // 3. MMCSS Games CPU/GPU Scheduling Priority
    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kMmcssPath)) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"SystemResponsiveness", 0);
    }
    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kGamesTaskPath)) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"GPU Priority", 8);
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Priority", 6);
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Scheduling Category", L"High");
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"SFIO Priority", L"High");
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Background Only", L"False");
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Clock Rate", 10000);
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Latency Sensitive", L"True");
    }
    log("[ROB-ADMIN] OK: Optimized MMCSS Games CPU/GPU scheduling priority.");

    // 4. Global All-Games Kernel FPS Boost: Foreground priority (0x26), Win11 sub-ms timers, keep kernel drivers in RAM (>=16GB), no CPU power throttling & no GameDVR capture hook
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", 0x26);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", 1);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", 1);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGameDvrPolicyPath, L"AllowGameDVR", 0);

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    bool locked_kernel = false;
    if (GlobalMemoryStatusEx(&ms) && ms.ullTotalPhys >= 15ULL * 1024ULL * 1024ULL * 1024ULL) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMemMgmtPath, L"DisablePagingExecutive", 1);
        locked_kernel = true;
    }
    log(std::string("[ROB-ADMIN] OK: Enabled foreground CPU scheduler (0x26), sub-ms timer precision, disabled CPU power throttling & GameDVR capture") +
        (locked_kernel ? ", locked kernel drivers in RAM (DisablePagingExecutive=1)." : "."));
}

bool run_elevated_worker(const std::wstring& mode_flag, const fs::path& backup_root, const LogFn& log) {
    fs::path log_file = backup_root / "backups" / "admin_worker.log";
    std::error_code ec;
    fs::create_directories(log_file.parent_path(), ec);
    fs::remove(log_file, ec);

    std::wstring self = winu::get_self_exe_path();
    std::wstring params = mode_flag + L" \"" + backup_root.wstring() + L"\"";

    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = self.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        log("[ROB-ADMIN] Cancelled or failed UAC elevation.");
        return false;
    }
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        CloseHandle(sei.hProcess);
    }
    std::string out;
    if (winu::read_file_bytes(log_file, out)) {
        bool crlf = false;
        for (const auto& line : winu::split_lines_preserve(out, crlf)) {
            if (!line.empty()) log(line);
        }
        fs::remove(log_file, ec);
    }
    return true;
}

void apply_admin_tweaks(const fs::path& backup_root, const LogFn& log) {
    if (winu::is_elevated()) {
        apply_admin_tweaks_direct(backup_root, log);
    } else {
        log("[ROB-ADMIN] Requesting Administrator (UAC) elevation...");
        run_elevated_worker(L"--worker-admin-apply", backup_root, log);
    }
}

} // namespace robopt
