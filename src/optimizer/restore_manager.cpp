#include "optimizer/restore_manager.hpp"

#include "common/json_mini.hpp"
#include "optimizer/game_optimizer.hpp"
#include "optimizer/power_manager.hpp"
#include "optimizer/system_network.hpp"

#include <sstream>

namespace robopt {

namespace j = json_mini;

namespace {

constexpr const wchar_t* kTcpIfBasePath    = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces";
constexpr const wchar_t* kPschedPolicyPath = L"SOFTWARE\\Policies\\Microsoft\\Windows\\Psched";

bool has_legacy_network_overrides(const fs::path& backup_dir) {
    std::error_code ec;
    if (fs::exists(backup_dir / "net_adapter_backup.json", ec) ||
        fs::exists(backup_dir / "tcp_interfaces_backup.json", ec) ||
        fs::exists(backup_dir / "netsh_tcp_backup.json", ec)) {
        return true;
    }

    DWORD d = 0;
    if (winu::reg_read_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"NetworkThrottlingIndex", d) && d != 10) {
        return true;
    }
    if (winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit", d)) {
        return true;
    }

    HKEY hIf = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kTcpIfBasePath, 0, KEY_ENUMERATE_SUB_KEYS, &hIf) == ERROR_SUCCESS) {
        wchar_t sub[256];
        bool found = false;
        for (DWORD i = 0; !found; ++i) {
            DWORD len = static_cast<DWORD>(sizeof(sub) / sizeof(sub[0]));
            if (RegEnumKeyExW(hIf, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring sk = std::wstring(kTcpIfBasePath) + L"\\" + sub;
            for (const wchar_t* val_name : {L"TcpAckFrequency", L"TCPNoDelay", L"TcpDelAckTicks"}) {
                if (winu::reg_read_dword(HKEY_LOCAL_MACHINE, sk, val_name, d)) {
                    found = true;
                    break;
                }
            }
        }
        RegCloseKey(hIf);
        if (found) return true;
    }
    return false;
}

} // namespace

std::string get_system_summary(const fs::path& backup_root) {
    fs::path steam_root = winu::get_steam_install_path();
    auto libs = winu::get_steam_library_paths(steam_root);
    fs::path game_dir = winu::find_rob_run_game_dir(libs);
    fs::path settings_dir = winu::get_local_low_path() / "Kefir" / "ROB RUN" / "settings";
    int w = 1920, h = 1080, hz = 60;
    winu::get_monitor_native_resolution(w, h, &hz);
    int w43 = 1440, h43 = 1080, hz43 = hz;
    winu::compute_auto_4x3_resolution(w43, h43, &hz43);
    std::string gpu_name;
    int vram = 4096;
    winu::get_gpu_info(gpu_name, vram);
    std::string pp = get_active_power_plan_guid();
    bool rob_open = winu::is_process_running(L"rob run.exe");
    bool steam_open = winu::is_process_running(L"steam.exe");

    int dat_count = 0;
    std::error_code ec;
    if (fs::exists(settings_dir, ec)) {
        for (auto& e : fs::directory_iterator(settings_dir, ec)) {
            if (e.is_regular_file()) {
                std::wstring fn = winu::to_lower_w(e.path().filename().wstring());
                if (fn.rfind(L"settings_steam_4262460_", 0) == 0 && e.path().extension() == L".dat") ++dat_count;
            }
        }
    }

    std::ostringstream oss;
    oss << "RobOpt — Universal ROB RUN FPS Optimizer (Native C++)\n\n"
        << "GPU: " << gpu_name << " (" << vram << " MB VRAM)\n"
        << "Display (Native): " << w << "x" << h << " @ " << hz << " Hz\n"
        << "Auto 4:3 (No Bars): " << w43 << "x" << h43 << " @ " << hz43 << " Hz\n"
        << "Active Power Plan: " << (pp.empty() ? "Unknown" : pp) << "\n"
        << "Steam Root: " << (steam_root.empty() ? "Not found" : winu::wide_to_utf8(steam_root.wstring())) << "\n"
        << "ROB RUN Dir: " << (game_dir.empty() ? "Not found" : winu::wide_to_utf8(game_dir.wstring())) << "\n"
        << "Settings Profiles Found: " << dat_count << " (" << winu::wide_to_utf8(settings_dir.wstring()) << ")\n"
        << "Backups Dir: " << winu::wide_to_utf8((backup_root / "backups").wstring()) << "\n"
        << "Running: ROB RUN=" << (rob_open ? "Yes" : "No") << ", Steam=" << (steam_open ? "Yes" : "No");
    return oss.str();
}

void reset_network_defaults_direct(const fs::path& backup_root, const LogFn& log) {
    fs::path backup_dir = backup_root / "backups";
    std::error_code ec;

    // 1. Remove per-interface TCP overrides (TcpAckFrequency, TCPNoDelay, TcpDelAckTicks)
    int removed_if_vals = 0;
    HKEY hIf = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kTcpIfBasePath, 0, KEY_ENUMERATE_SUB_KEYS, &hIf) == ERROR_SUCCESS) {
        wchar_t sub[256];
        for (DWORD i = 0;; ++i) {
            DWORD len = static_cast<DWORD>(sizeof(sub) / sizeof(sub[0]));
            if (RegEnumKeyExW(hIf, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring sk = std::wstring(kTcpIfBasePath) + L"\\" + sub;
            for (const wchar_t* val_name : {L"TcpAckFrequency", L"TCPNoDelay", L"TcpDelAckTicks"}) {
                DWORD dummy = 0;
                if (winu::reg_read_dword(HKEY_LOCAL_MACHINE, sk, val_name, dummy)) {
                    winu::reg_delete_value(HKEY_LOCAL_MACHINE, sk, val_name);
                    ++removed_if_vals;
                }
            }
        }
        RegCloseKey(hIf);
    }
    log("[ROB-NET] OK: Cleared per-interface TCP overrides (" + std::to_string(removed_if_vals) + " values removed).");

    // 2. Restore Windows default MMCSS NetworkThrottlingIndex (10) & remove QoS NonBestEffortLimit
    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kMmcssPath)) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"NetworkThrottlingIndex", 10);
    }
    winu::reg_delete_value(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit");
    log("[ROB-NET] OK: Restored NetworkThrottlingIndex=10 & cleared QoS NonBestEffortLimit.");

    // 3. Reset netsh TCP globals, Winsock, IP stack & DNS cache
    winu::run_hidden_command(L"netsh int tcp set global autotuninglevel=normal");
    winu::run_hidden_command(L"netsh int tcp set global ecncapability=default");
    winu::run_hidden_command(L"netsh int tcp set global timestamps=default");
    winu::run_hidden_command(L"netsh winsock reset");
    winu::run_hidden_command(L"netsh int ip reset");
    winu::run_hidden_command(L"ipconfig /flushdns");

    fs::remove(backup_dir / "net_adapter_backup.json", ec);
    fs::remove(backup_dir / "tcp_interfaces_backup.json", ec);
    fs::remove(backup_dir / "netsh_tcp_backup.json", ec);

    log("[ROB-NET] OK: Reset netsh TCP globals, Winsock, IP stack & DNS cache to Windows defaults (restart PC to complete).");
}

void reset_network_defaults(const fs::path& backup_root, const LogFn& log) {
    if (winu::is_elevated()) {
        reset_network_defaults_direct(backup_root, log);
    } else {
        log("[ROB-NET] Requesting Administrator (UAC) elevation to reset Windows network settings to default...");
        run_elevated_worker(L"--worker-net-reset", backup_root, log);
    }
}

void restore_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log) {
    fs::path backup_dir = backup_root / "backups";
    std::error_code ec;

    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kIfeoBasePath)) {
        winu::reg_delete_tree(HKEY_LOCAL_MACHINE, kIfeoBasePath);
        log("[ROB-ADMIN] OK: Removed IFEO PerfOptions for ROB RUN.exe.");
    }

    fs::path admin_bak = backup_dir / "admin_reg_backup.json";
    std::string raw;
    if (winu::read_file_bytes(admin_bak, raw)) {
        try {
            j::Value b = j::parse(raw);
            if (const j::Value* v = b.get("HwSchMode")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kGpuSchedPath, L"HwSchMode");
                else winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGpuSchedPath, L"HwSchMode", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("SystemResponsiveness")) {
                if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"SystemResponsiveness", static_cast<DWORD>(v->int_val));
            }
            if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kGamesTaskPath)) {
                if (const j::Value* v = b.get("Games_GpuPriority")) {
                    if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"GPU Priority", static_cast<DWORD>(v->int_val));
                }
                if (const j::Value* v = b.get("Games_Priority")) {
                    if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Priority", static_cast<DWORD>(v->int_val));
                }
                if (const j::Value* v = b.get("Games_SchedulingCategory")) {
                    if (v->type == j::Type::String) winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Scheduling Category", winu::utf8_to_wide(v->str_val));
                }
                if (const j::Value* v = b.get("Games_SfioPriority")) {
                    if (v->type == j::Type::String) winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"SFIO Priority", winu::utf8_to_wide(v->str_val));
                }
                if (const j::Value* v = b.get("Games_BackgroundOnly")) {
                    if (v->type == j::Type::String) winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Background Only", winu::utf8_to_wide(v->str_val));
                }
                if (const j::Value* v = b.get("Games_ClockRate")) {
                    if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Clock Rate", static_cast<DWORD>(v->int_val));
                }
                if (const j::Value* v = b.get("Games_LatencySensitive")) {
                    if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Latency Sensitive");
                    else if (v->type == j::Type::String) winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Latency Sensitive", winu::utf8_to_wide(v->str_val));
                }
            }
            if (const j::Value* v = b.get("Win32PrioritySeparation")) {
                if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("GlobalTimerResolutionRequests")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("DisablePagingExecutive")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kMemMgmtPath, L"DisablePagingExecutive");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMemMgmtPath, L"DisablePagingExecutive", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("PowerThrottlingOff")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("AllowGameDVR")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kGameDvrPolicyPath, L"AllowGameDVR");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGameDvrPolicyPath, L"AllowGameDVR", static_cast<DWORD>(v->int_val));
            }
        } catch (...) { }
        fs::remove(admin_bak, ec);
        log("[ROB-ADMIN] OK: Restored HKLM GPU scheduler, MMCSS & Power Throttling settings.");
    }

    if (has_legacy_network_overrides(backup_dir)) {
        reset_network_defaults_direct(backup_root, log);
    }
}

void restore_all(const fs::path& backup_root, const LogFn& log) {
    if (winu::is_process_running(L"rob run.exe") ||
        winu::is_process_running(L"start_protected_game.exe") ||
        winu::is_process_running(L"steam.exe")) {
        log("[ROB-OPT] WARNING: Close ROB RUN and Steam before reverting so files aren't overwritten.");
        return;
    }

    fs::path backup_dir = backup_root / "backups";
    fs::path steam_root = winu::get_steam_install_path();
    auto libs = winu::get_steam_library_paths(steam_root);
    fs::path game_dir = winu::find_rob_run_game_dir(libs);
    fs::path game_exe = game_dir.empty() ? fs::path() : (game_dir / "ROB RUN.exe");
    fs::path eac_exe = game_dir.empty() ? fs::path() : (game_dir / "start_protected_game.exe");
    fs::path settings_dir = winu::get_local_low_path() / "Kefir" / "ROB RUN" / "settings";
    fs::path steam_userdata = steam_root.empty() ? fs::path() : (steam_root / "userdata");

    std::error_code ec;
    // 1. Restore settings_*.dat
    if (fs::exists(backup_dir, ec) && fs::exists(settings_dir, ec)) {
        for (auto& entry : fs::directory_iterator(backup_dir, ec)) {
            if (!entry.is_regular_file()) continue;
            std::wstring fn = entry.path().filename().wstring();
            if (fn.rfind(L"settings_", 0) == 0 && fn.size() > 14 && fn.substr(fn.size() - 5) == L".orig") {
                std::wstring orig_name = fn.substr(9, fn.size() - 9 - 5);
                fs::path dest = settings_dir / orig_name;
                fs::copy_file(entry.path(), dest, fs::copy_options::overwrite_existing, ec);
                if (!ec) {
                    fs::remove(entry.path(), ec);
                    log("[ROB-OPT] OK: Restored game settings: " + winu::wide_to_utf8(dest.wstring()));
                }
            }
        }
    }

    // 2. Clean Steam LaunchOptions if any hook present
    clear_old_steam_launch_wrapper(steam_userdata, backup_dir, false, log);
    fs::remove(backup_dir / "steam_launch_backup.json", ec);
    if (fs::exists(backup_dir, ec)) {
        for (auto& entry : fs::directory_iterator(backup_dir, ec)) {
            std::wstring fn = entry.path().filename().wstring();
            if (fn.rfind(L"steam_", 0) == 0 && fn.size() > 5 && fn.substr(fn.size() - 5) == L".orig") {
                fs::remove(entry.path(), ec);
            }
        }
    }

    // 3. Restore User State
    fs::path state_file = backup_dir / "user_state_backup.json";
    std::string raw;
    if (winu::read_file_bytes(state_file, raw)) {
        try {
            j::Value st = j::parse(raw);
            if (const j::Value* v = st.get("PowerPlanGuid")) {
                if (v->type == j::Type::String) {
                    std::vector<std::pair<std::string, DWORD>> saved_ac_vals;
                    for (const auto& spec : get_tuned_power_specs()) {
                        if (const j::Value* sv = st.get(spec.backup_key)) {
                            if (sv->type == j::Type::Number) {
                                saved_ac_vals.emplace_back(spec.backup_key, static_cast<DWORD>(sv->int_val));
                            }
                        }
                    }
                    restore_power_settings(v->str_val, saved_ac_vals, log);
                }
            }

            auto restore_str_reg = [](const wchar_t* path, const std::wstring& name, const j::Value* v) {
                if (!v || v->type == j::Type::Null) winu::reg_delete_value(HKEY_CURRENT_USER, path, name);
                else if (v->type == j::Type::String) winu::reg_write_string(HKEY_CURRENT_USER, path, name, winu::utf8_to_wide(v->str_val));
            };
            auto restore_dw_reg = [](const wchar_t* path, const wchar_t* name, const j::Value* v) {
                if (!v || v->type == j::Type::Null) winu::reg_delete_value(HKEY_CURRENT_USER, path, name);
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_CURRENT_USER, path, name, static_cast<DWORD>(v->int_val));
            };

            if (const j::Value* ge = st.get("GameExe")) {
                if (ge->type == j::Type::String) restore_str_reg(kGpuPrefRegPath, winu::utf8_to_wide(ge->str_val), st.get("PrevGameGpuPref"));
                if (ge->type == j::Type::String) restore_str_reg(kAppCompatLayersPath, winu::utf8_to_wide(ge->str_val), st.get("PrevGameAppCompat"));
            }
            if (!game_exe.empty()) restore_str_reg(kGpuPrefRegPath, game_exe.wstring(), st.get("PrevGameGpuPref"));
            if (!game_exe.empty()) restore_str_reg(kAppCompatLayersPath, game_exe.wstring(), st.get("PrevGameAppCompat"));

            if (const j::Value* ee = st.get("EacExe")) {
                if (ee->type == j::Type::String) restore_str_reg(kGpuPrefRegPath, winu::utf8_to_wide(ee->str_val), st.get("PrevEacGpuPref"));
            }
            if (!eac_exe.empty()) restore_str_reg(kGpuPrefRegPath, eac_exe.wstring(), st.get("PrevEacGpuPref"));
            if (st.has("PrevDirectXGlobalSettings")) {
                restore_str_reg(kGpuPrefRegPath, L"DirectXUserGlobalSettings", st.get("PrevDirectXGlobalSettings"));
            }
            log("[ROB-OPT] OK: Reverted UserGpuPreferences & AppCompat layers.");

            restore_dw_reg(kGameBarRegPath, L"AutoGameModeEnabled", st.get("PrevAutoGameMode"));
            restore_dw_reg(kGameBarRegPath, L"AllowAutoGameMode", st.get("PrevAllowAutoGameMode"));
            restore_dw_reg(kGameBarRegPath, L"GamePanelStartupTipIndex", st.get("PrevGameBarTipIndex"));
            restore_dw_reg(kGameBarRegPath, L"ShowStartupPanel", st.get("PrevShowStartupPanel"));
            restore_dw_reg(kGameDvrRegPath, L"AppCaptureEnabled", st.get("PrevAppCaptureEnabled"));
            restore_dw_reg(kGameDvrRegPath, L"HistoricalCaptureEnabled", st.get("PrevHistoricalCaptureEnabled"));
            restore_dw_reg(kGameCfgStorePath, L"GameDVR_Enabled", st.get("PrevGameDvrEnabled"));
            restore_dw_reg(kGameCfgStorePath, L"GameDVR_FSEBehaviorMode", st.get("PrevFseBehaviorMode"));
            restore_dw_reg(kGameCfgStorePath, L"GameDVR_HonorUserFSEBehaviorMode", st.get("PrevHonorFseBehaviorMode"));
            restore_dw_reg(kGameCfgStorePath, L"GameDVR_DXGIHonorFSEWindowsCompatible", st.get("PrevDxgiHonorFse"));
            restore_dw_reg(kGameCfgStorePath, L"GameDVR_EFSEFeatureFlags", st.get("PrevEfseFlags"));
            restore_dw_reg(kBgAppsRegPath, L"GlobalUserDisabled", st.get("PrevBgAppsDisabled"));
            log("[ROB-OPT] OK: Reverted Windows Game Mode, Game Bar & Game DVR registry.");

            if (const j::Value* ue = st.get("UnityRegExisted")) {
                if (ue->type == j::Type::Bool && ue->bool_val && winu::reg_key_exists(HKEY_CURRENT_USER, kUnityRegPath)) {
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Width_h182942802", st.get("PrevUnityWidth"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Height_h2627697771", st.get("PrevUnityHeight"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Window Width_h2524650974", st.get("PrevUnityWinWidth"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Window Height_h1684712807", st.get("PrevUnityWinHeight"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254", st.get("PrevUnityUseNative"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806", st.get("PrevUnityFullscreenMode"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager RefreshRate Numerator_h3473131500", st.get("PrevUnityRefreshNum"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager RefreshRate Denominator_h3597814599", st.get("PrevUnityRefreshDen"));
                    if (st.has("PrevUnityNativeRefreshNum")) {
                        restore_dw_reg(kUnityRegPath, L"Screenmanager Native RefreshRate Numerator_h4243137005", st.get("PrevUnityNativeRefreshNum"));
                    }
                    if (st.has("PrevUnityNativeRefreshDen")) {
                        restore_dw_reg(kUnityRegPath, L"Screenmanager Native RefreshRate Denominator_h3121420550", st.get("PrevUnityNativeRefreshDen"));
                    }
                    log("[ROB-OPT] OK: Reverted Unity display registry.");
                }
            }
            if (winu::is_display_stretched_4x3()) {
                winu::restore_display_mode_native(log);
            }
            if (const j::Value* ds = st.get("PrevDisplayScalings")) {
                if (ds->type == j::Type::Array && !ds->arr_val.empty()) {
                    std::vector<int> prev_scalings;
                    for (const auto& item : ds->arr_val) {
                        if (item.type == j::Type::Number) prev_scalings.push_back(static_cast<int>(item.int_val));
                    }
                    winu::restore_display_scaling(prev_scalings, log);
                }
            }
        } catch (...) { }
        fs::remove(state_file, ec);
    }

    // 4. Revert Admin Tweaks (and any legacy network overrides) if any exist
    bool has_admin = fs::exists(backup_dir / "admin_reg_backup.json", ec) ||
                     winu::reg_key_exists(HKEY_LOCAL_MACHINE, kIfeoBasePath) ||
                     has_legacy_network_overrides(backup_dir);
    if (has_admin) {
        if (winu::is_elevated()) {
            restore_admin_tweaks_direct(backup_root, log);
        } else {
            log("[ROB-ADMIN] Requesting Administrator (UAC) elevation to revert HKLM FPS tweaks...");
            run_elevated_worker(L"--worker-admin-restore", backup_root, log);
        }
    }

    fs::remove(backup_dir / "selected_profile.txt", ec);
    fs::remove(backup_root / "launch.log", ec);
    log("[ROB-OPT] OK: All settings reverted successfully.");
}

} // namespace robopt
