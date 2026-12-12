#include "optimizer/game_optimizer.hpp"

#include "common/json_mini.hpp"
#include "optimizer/power_manager.hpp"

#include <exception>
#include <regex>

namespace robopt {

namespace j = json_mini;

namespace {

void save_initial_user_state(const fs::path& backup_dir, const fs::path& game_exe, const fs::path& eac_exe) {
    fs::path state_file = backup_dir / "user_state_backup.json";
    std::error_code ec;
    if (fs::exists(state_file, ec)) return;

    j::Value st = j::Value::make_object();
    std::string pp = get_active_power_plan_guid();
    st.set("PowerPlanGuid", pp.empty() ? j::Value::make_null() : j::Value::make_string(pp));
    st.set("GameExe", game_exe.empty() ? j::Value::make_null() : j::Value::make_string(winu::wide_to_utf8(game_exe.wstring())));
    st.set("EacExe", eac_exe.empty() ? j::Value::make_null() : j::Value::make_string(winu::wide_to_utf8(eac_exe.wstring())));

    std::wstring tmp;
    if (!game_exe.empty() && winu::reg_read_string(HKEY_CURRENT_USER, kGpuPrefRegPath, game_exe.wstring(), tmp)) {
        st.set("PrevGameGpuPref", j::Value::make_string(winu::wide_to_utf8(tmp)));
    } else {
        st.set("PrevGameGpuPref", j::Value::make_null());
    }
    if (!eac_exe.empty() && winu::reg_read_string(HKEY_CURRENT_USER, kGpuPrefRegPath, eac_exe.wstring(), tmp)) {
        st.set("PrevEacGpuPref", j::Value::make_string(winu::wide_to_utf8(tmp)));
    } else {
        st.set("PrevEacGpuPref", j::Value::make_null());
    }

    auto read_dw = [](HKEY root, const wchar_t* key, const wchar_t* name) -> j::Value {
        DWORD d = 0;
        if (winu::reg_read_dword(root, key, name, d)) return j::Value::make_int(d);
        return j::Value::make_null();
    };
    st.set("PrevAutoGameMode", read_dw(HKEY_CURRENT_USER, kGameBarRegPath, L"AutoGameModeEnabled"));
    st.set("PrevAllowAutoGameMode", read_dw(HKEY_CURRENT_USER, kGameBarRegPath, L"AllowAutoGameMode"));
    st.set("PrevGameBarTipIndex", read_dw(HKEY_CURRENT_USER, kGameBarRegPath, L"GamePanelStartupTipIndex"));
    st.set("PrevShowStartupPanel", read_dw(HKEY_CURRENT_USER, kGameBarRegPath, L"ShowStartupPanel"));
    st.set("PrevAppCaptureEnabled", read_dw(HKEY_CURRENT_USER, kGameDvrRegPath, L"AppCaptureEnabled"));
    st.set("PrevHistoricalCaptureEnabled", read_dw(HKEY_CURRENT_USER, kGameDvrRegPath, L"HistoricalCaptureEnabled"));
    st.set("PrevGameDvrEnabled", read_dw(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_Enabled"));
    st.set("PrevFseBehaviorMode", read_dw(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_FSEBehaviorMode"));
    st.set("PrevHonorFseBehaviorMode", read_dw(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_HonorUserFSEBehaviorMode"));
    st.set("PrevDxgiHonorFse", read_dw(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_DXGIHonorFSEWindowsCompatible"));
    st.set("PrevEfseFlags", read_dw(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_EFSEFeatureFlags"));
    st.set("PrevBgAppsDisabled", read_dw(HKEY_CURRENT_USER, kBgAppsRegPath, L"GlobalUserDisabled"));
    {
        GUID active_g{};
        if (!pp.empty() && str_to_guid(pp, active_g)) {
            GUID sub_proc{}, set_minproc{}, sub_pcie{}, set_aspm{}, sub_usb{}, set_usbsus{};
            str_to_guid("54533251-82be-4824-96c1-47b60b740d00", sub_proc);
            str_to_guid("893dee8e-2bef-41e0-89c6-b55d0929964c", set_minproc);
            str_to_guid("501a4d13-42af-4429-9fd1-a8218c268e20", sub_pcie);
            str_to_guid("ee12f906-d277-404b-b6da-e5fa1a576df5", set_aspm);
            str_to_guid("2a737441-1930-4402-8d77-b2bebba308a3", sub_usb);
            str_to_guid("48e6b7a6-50f5-4782-a5d4-53bb8f07e226", set_usbsus);
            DWORD val = 0;
            st.set("PrevAcMinProc", read_power_ac_index(active_g, sub_proc, set_minproc, val) ? j::Value::make_int(val) : j::Value::make_null());
            st.set("PrevAcPcieAspm", read_power_ac_index(active_g, sub_pcie, set_aspm, val) ? j::Value::make_int(val) : j::Value::make_null());
            st.set("PrevAcUsbSuspend", read_power_ac_index(active_g, sub_usb, set_usbsus, val) ? j::Value::make_int(val) : j::Value::make_null());
        }
    }
    if (!game_exe.empty() && winu::reg_read_string(HKEY_CURRENT_USER, kAppCompatLayersPath, game_exe.wstring(), tmp)) {
        st.set("PrevGameAppCompat", j::Value::make_string(winu::wide_to_utf8(tmp)));
    } else {
        st.set("PrevGameAppCompat", j::Value::make_null());
    }

    st.set("UnityRegExisted", j::Value::make_bool(winu::reg_key_exists(HKEY_CURRENT_USER, kUnityRegPath)));
    st.set("PrevUnityWidth", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Width_h182942802"));
    st.set("PrevUnityHeight", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Height_h2627697771"));
    st.set("PrevUnityWinWidth", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Window Width_h2524650974"));
    st.set("PrevUnityWinHeight", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Window Height_h1684712807"));
    st.set("PrevUnityUseNative", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254"));
    st.set("PrevUnityFullscreenMode", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806"));
    st.set("PrevUnityRefreshNum", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager RefreshRate Numerator_h3473131500"));
    st.set("PrevUnityRefreshDen", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager RefreshRate Denominator_h3597814599"));
    st.set("PrevDisplayScalings", j::Value::make_array());

    winu::write_file_bytes(state_file, j::dump(st, true));
}

bool is_auto_4x3_token(const std::string& raw) {
    std::string s = winu::to_lower(raw);
    return s == "4:3" || s == "4x3" || s == "4:3 auto" || s == "auto 4:3" ||
           s == "4:3 stretched" || s == "4:3 stretched (auto)";
}

void record_display_scalings_if_missing(const fs::path& backup_dir, const std::vector<int>& prev_scalings) {
    if (prev_scalings.empty()) return;
    fs::path state_file = backup_dir / "user_state_backup.json";
    std::string raw;
    if (!winu::read_file_bytes(state_file, raw)) return;
    try {
        j::Value st = j::parse(raw);
        const j::Value* cur = st.get("PrevDisplayScalings");
        if (!cur || cur->type != j::Type::Array || cur->arr_val.empty()) {
            j::Value arr = j::Value::make_array();
            for (int v : prev_scalings) arr.arr_val.push_back(j::Value::make_int(v));
            st.set("PrevDisplayScalings", arr);
            winu::write_file_bytes(state_file, j::dump(st, true));
        }
    } catch (...) { }
}

bool update_vdf_launch_options(const fs::path& vdf_path, const std::string& new_val, std::string& prev_val, bool only_if_robrun_hook) {
    std::string raw;
    if (!winu::read_file_bytes(vdf_path, raw)) return false;
    bool crlf = false;
    std::vector<std::string> lines = winu::split_lines_preserve(raw, crlf);

    bool in_apps = false;
    bool updated = false;
    std::regex re_apps(R"rx(^\s*"Apps"\s*$)rx");
    std::regex re_app(R"rx(^(\s*)"4262460"\s*$)rx");
    std::regex re_open(R"rx(^\s*\{\s*$)rx");
    std::regex re_close(R"rx(^\s*\}\s*$)rx");
    std::regex re_launch(R"rx(^(\s*)"LaunchOptions"\s+"((?:[^"\\]|\\.)*)"\s*$)rx");

    for (size_t i = 0; i < lines.size(); ++i) {
        if (std::regex_match(lines[i], re_apps)) {
            in_apps = true;
            continue;
        }
        std::smatch m_app;
        if (in_apps && std::regex_match(lines[i], m_app, re_app)) {
            int depth = 0;
            for (size_t k = i + 1; k < lines.size(); ++k) {
                if (std::regex_match(lines[k], re_open)) {
                    ++depth;
                } else if (std::regex_match(lines[k], re_close)) {
                    --depth;
                    if (depth == 0) break;
                } else if (depth == 1) {
                    std::smatch m_lo;
                    if (std::regex_match(lines[k], m_lo, re_launch)) {
                        prev_val = m_lo[2].str();
                        if (only_if_robrun_hook && prev_val.find("launch_robrun.") == std::string::npos) {
                            return false;
                        }
                        lines[k] = m_lo[1].str() + "\"LaunchOptions\"\t\t\"" + new_val + "\"";
                        updated = true;
                        break;
                    }
                }
            }
            if (updated) break;
        }
    }

    if (!updated) return false;
    std::string sep = crlf ? "\r\n" : "\n";
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        out += lines[i];
        out += sep;
    }
    return winu::write_file_bytes(vdf_path, out);
}

} // namespace

int recommended_texture_budget_mb(Profile prof, int vram_mb) {
    if (prof == Profile::Potato) {
        if (vram_mb >= 6000) return 2048;
        if (vram_mb >= 3500) return 1024;
        return 512;
    } else if (prof == Profile::FullQuality) {
        if (vram_mb >= 8000) return 3072;
        if (vram_mb >= 5500) return 2048;
        if (vram_mb >= 3500) return 1024;
        return 512;
    } else {
        if (vram_mb >= 8000) return 3072;
        if (vram_mb >= 5500) return 2048;
        if (vram_mb >= 3500) return 1024;
        return 512;
    }
}

void ensure_backup(const fs::path& src, const fs::path& backup_dir, const std::string& tag, const LogFn& log) {
    std::error_code ec;
    if (!fs::exists(src, ec)) return;
    fs::path dst = backup_dir / (winu::utf8_to_wide(tag + "_") + src.filename().wstring() + L".orig");
    if (!fs::exists(dst, ec)) {
        fs::create_directories(backup_dir, ec);
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        if (!ec) log("[ROB-OPT] Saved initial backup: " + winu::wide_to_utf8(dst.wstring()));
    }
}

void clear_old_steam_launch_wrapper(const fs::path& steam_userdata, const fs::path& backup_dir, bool steam_running, const LogFn& log) {
    std::error_code ec;
    if (steam_userdata.empty() || !fs::exists(steam_userdata, ec)) return;

    std::vector<fs::path> vdfs;
    for (auto& entry : fs::recursive_directory_iterator(steam_userdata, fs::directory_options::skip_permission_denied, ec)) {
        if (entry.is_regular_file() && winu::to_lower_w(entry.path().filename().wstring()) == L"localconfig.vdf") {
            std::string content;
            if (winu::read_file_bytes(entry.path(), content) && content.find("launch_robrun.") != std::string::npos) {
                vdfs.push_back(entry.path());
            }
        }
    }
    if (vdfs.empty()) return;

    if (steam_running) {
        log("[ROB-OPT] WARNING: Steam is running and still has an old launch_robrun LaunchOptions hook.");
        log("[ROB-OPT] WARNING: Close Steam (or click 'Close Game & Steam') and re-run, or clear Launch Options in Steam.");
        return;
    }

    j::Value launch_map = j::Value::make_object();
    std::string lm_raw;
    if (winu::read_file_bytes(backup_dir / "steam_launch_backup.json", lm_raw)) {
        try { launch_map = j::parse(lm_raw); } catch (...) { }
    }

    for (const auto& vdf : vdfs) {
        std::string uid = winu::wide_to_utf8(vdf.parent_path().parent_path().filename().wstring());
        std::string restore_val;
        if (const j::Value* v = launch_map.get(uid)) {
            if (v->type == j::Type::String) restore_val = v->str_val;
        }
        std::string prev;
        if (update_vdf_launch_options(vdf, restore_val, prev, true)) {
            log("[ROB-OPT] OK: Removed old per-launch wrapper from Steam LaunchOptions for user " + uid + ".");
        }
    }
}

void apply_user_optimization(const UserOptions& opts, const fs::path& backup_root, const LogFn& log) {
    Profile prof = opts.profile;
    fs::path backup_dir = backup_root / "backups";
    fs::path steam_root = winu::get_steam_install_path();
    auto libs = winu::get_steam_library_paths(steam_root);
    fs::path game_dir = winu::find_rob_run_game_dir(libs);
    fs::path game_exe = game_dir.empty() ? fs::path() : (game_dir / "ROB RUN.exe");
    fs::path eac_exe = game_dir.empty() ? fs::path() : (game_dir / "start_protected_game.exe");
    fs::path local_low = winu::get_local_low_path();
    fs::path settings_dir = local_low / "Kefir" / "ROB RUN" / "settings";
    fs::path steam_userdata = steam_root.empty() ? fs::path() : (steam_root / "userdata");

    log("[ROB-OPT] Steam root : " + (steam_root.empty() ? std::string("Not found") : winu::wide_to_utf8(steam_root.wstring())));
    log("[ROB-OPT] ROB RUN    : " + (game_dir.empty() ? std::string("Not found") : winu::wide_to_utf8(game_dir.wstring())));
    log("[ROB-OPT] Settings   : " + winu::wide_to_utf8(settings_dir.wstring()));

    int nat_w = 1920, nat_h = 1080, nat_hz = 60;
    winu::get_monitor_native_resolution(nat_w, nat_h, &nat_hz);

    int res_w = nat_w, res_h = nat_h, target_hz = nat_hz;
    bool want_4x3 = opts.stretch_4x3 || is_auto_4x3_token(opts.custom_resolution);
    bool stretched_mode = false;

    if (want_4x3) {
        bool exact_ok = true;
        winu::compute_auto_4x3_resolution(res_w, res_h, &target_hz, &exact_ok);
        stretched_mode = true;
        log("[ROB-OPT] Auto 4:3 Stretched for monitor " + std::to_string(nat_w) + "x" + std::to_string(nat_h) +
            " -> " + std::to_string(res_w) + "x" + std::to_string(res_h) + " @ " + std::to_string(target_hz) + "Hz" +
            (exact_ok ? "" : " (nearest driver-supported 4:3 mode)"));
    } else if (!opts.custom_resolution.empty() && winu::to_lower(opts.custom_resolution) != "auto") {
        std::regex re_res(R"rx(^(\d{3,5})x(\d{3,5})$)rx");
        std::smatch mr;
        if (std::regex_match(opts.custom_resolution, mr, re_res)) {
            int cw = std::stoi(mr[1].str());
            int ch = std::stoi(mr[2].str());
            if (cw >= 640 && ch >= 480) {
                res_w = cw;
                res_h = ch;
                winu::get_mode_max_hz(res_w, res_h, target_hz);
                if (cw * nat_h != ch * nat_w) stretched_mode = true;
            }
        } else {
            log("[ROB-OPT] WARNING: Invalid custom resolution '" + opts.custom_resolution + "', using native.");
        }
    }

    bool use_exclusive_fs = opts.exclusive_fullscreen || stretched_mode;
    if (stretched_mode && !opts.exclusive_fullscreen) {
        log("[ROB-OPT] INFO: Switched Fullscreen -> Exclusive (Low Latency) so 4:3 / stretched resolution fills the panel without black bars.");
    }

    std::string res_text = std::to_string(res_w) + "x" + std::to_string(res_h);
    int vram_mb = winu::get_gpu_vram_mb();

    save_initial_user_state(backup_dir, game_exe, eac_exe);
    activate_high_perf_power_plan(log);
    tune_active_power_ac_subsettings(log);

    if (stretched_mode) {
        std::vector<int> prev_scalings;
        winu::set_display_stretched_scaling(&prev_scalings, log);
        record_display_scalings_if_missing(backup_dir, prev_scalings);
    }

    // GPU Preference (GpuPreference=2; without forcing SwapEffectUpgradeEnable=1)
    std::error_code ec;
    if (!game_exe.empty() && fs::exists(game_exe, ec)) {
        winu::reg_write_string(HKEY_CURRENT_USER, kGpuPrefRegPath, game_exe.wstring(), L"GpuPreference=2;");
    }
    if (!eac_exe.empty() && fs::exists(eac_exe, ec)) {
        winu::reg_write_string(HKEY_CURRENT_USER, kGpuPrefRegPath, eac_exe.wstring(), L"GpuPreference=2;");
    }
    log("[ROB-OPT] OK: Assigned High-Performance dedicated GPU for ROB RUN.");

    // Windows Game Mode, FSE & DVR
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameBarRegPath, L"AutoGameModeEnabled", 1);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameBarRegPath, L"AllowAutoGameMode", 1);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameBarRegPath, L"GamePanelStartupTipIndex", 3);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameBarRegPath, L"ShowStartupPanel", 0);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameDvrRegPath, L"AppCaptureEnabled", 0);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameDvrRegPath, L"HistoricalCaptureEnabled", 0);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_Enabled", 0);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_FSEBehaviorMode", 2);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_HonorUserFSEBehaviorMode", 1);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_DXGIHonorFSEWindowsCompatible", 1);
    winu::reg_write_dword(HKEY_CURRENT_USER, kGameCfgStorePath, L"GameDVR_EFSEFeatureFlags", 0);
    winu::reg_write_dword(HKEY_CURRENT_USER, kBgAppsRegPath, L"GlobalUserDisabled", 1);
    if (!game_exe.empty() && fs::exists(game_exe, ec)) {
        if (use_exclusive_fs) {
            winu::reg_write_string(HKEY_CURRENT_USER, kAppCompatLayersPath, game_exe.wstring(), L"~ DISABLEDXMAXIMIZEDWINDOWEDMODE");
        } else {
            winu::reg_delete_value(HKEY_CURRENT_USER, kAppCompatLayersPath, game_exe.wstring());
        }
    }
    log("[ROB-OPT] OK: Enabled Game Mode, FSE flip-model flags & disabled Game DVR + background UWP apps.");

    bool rob_running = winu::is_process_running(L"rob run.exe");
    bool steam_running = winu::is_process_running(L"steam.exe");

    // Back up existing settings_*.dat
    std::vector<fs::path> dat_files;
    if (fs::exists(settings_dir, ec)) {
        for (auto& entry : fs::directory_iterator(settings_dir, ec)) {
            if (entry.is_regular_file()) {
                std::wstring fn = winu::to_lower_w(entry.path().filename().wstring());
                if (fn.rfind(L"settings_steam_4262460_", 0) == 0 && entry.path().extension() == L".dat") {
                    dat_files.push_back(entry.path());
                    ensure_backup(entry.path(), backup_dir, "settings", log);
                }
            }
        }
    }

    if (rob_running) {
        log("[ROB-OPT] WARNING: ROB RUN is currently running! Skipping settings_*.dat and Unity display write.");
        log("[ROB-OPT] WARNING: Close ROB RUN (or click 'Close Game & Steam') and re-run.");
    } else {
        if (dat_files.empty()) {
            log("[ROB-OPT] WARNING: No settings_steam_4262460_*.dat found. Launch the game once first.");
        }
        int budget_mb = (opts.vram_budget_override_mb > 0) ? opts.vram_budget_override_mb : recommended_texture_budget_mb(prof, vram_mb);
        std::string prof_name = (prof == Profile::Potato) ? "Potato"
                              : (prof == Profile::FullQuality) ? "Max FPS (Full Quality)"
                              : "Competitive";

        for (const auto& df : dat_files) {
            std::string raw;
            if (!winu::read_file_bytes(df, raw)) continue;
            try {
                j::Value cfg = j::parse(raw);
                cfg.set("setting_quality", j::Value::make_string("custom"));
                cfg.set("anti_aliasing_mode_id_setting", j::Value::make_string(prof == Profile::FullQuality ? "smaa" : "disabled"));
                cfg.set("cast_shadow_setting", j::Value::make_string("disabled"));
                cfg.set("additional_lights_setting", j::Value::make_bool(false));
                cfg.set("additional_cast_lights_setting", j::Value::make_bool(false));
                cfg.set("post_processing_setting", j::Value::make_bool(prof == Profile::FullQuality));
                cfg.set("vsync_setting", j::Value::make_bool(false));
                cfg.set("frame_rate_setting", j::Value::make_int(0)); // Unconstrained
                cfg.set("depth_of_field", j::Value::make_bool(false));
                cfg.set("lod_cross_fade_setting", j::Value::make_bool(false));
                if (prof != Profile::FullQuality) {
                    cfg.set("hdr_setting", j::Value::make_bool(false));
                }
                cfg.set("hbao_setting", j::Value::make_bool(false));
                cfg.set("screen_space_reflections_setting", j::Value::make_bool(false));
                cfg.set("auto_exposure_setting", j::Value::make_bool(false));
                cfg.set("motion_blur_setting", j::Value::make_bool(false));
                cfg.set("ui_blur_setting", j::Value::make_bool(false));
                cfg.set("settings_grass", j::Value::make_string(prof == Profile::FullQuality ? "low" : "disabled"));
                cfg.set("grass_vibile_distance_factor_setting", j::Value::make_string("low"));
                cfg.set("settings_water", j::Value::make_string("minimum"));
                cfg.set("renderers_culling_preset_id_setting", j::Value::make_string("low"));
                if (prof != Profile::FullQuality) {
                    cfg.set("anisotropic_filtering", j::Value::make_int(0));
                }
                cfg.set("fullscreen_setting", j::Value::make_bool(true));
                cfg.set("resolution_setting", j::Value::make_string(res_text));
                cfg.set("streaming_mipmaps_memory_budget_v2", j::Value::make_int(budget_mb));
                if (cfg.has("streaming_mipmaps_memory_budget")) {
                    cfg.set("streaming_mipmaps_memory_budget", j::Value::make_int(budget_mb));
                }
                cfg.set("performance_info_fps", j::Value::make_bool(true));
                cfg.set("performance_info_ping", j::Value::make_bool(true));
                cfg.set("performance_info_packet_loss", j::Value::make_bool(true));

                if (prof == Profile::Potato) {
                    cfg.set("render_scale_setting", j::Value::make_double(0.7));
                    cfg.set("lod_bias_setting", j::Value::make_double(0.5));
                    cfg.set("global_texture_mipmap_limit", j::Value::make_int(2));
                } else if (prof == Profile::FullQuality) {
                    cfg.set("render_scale_setting", j::Value::make_double(1.0));
                    cfg.set("lod_bias_setting", j::Value::make_double(1.0));
                    cfg.set("global_texture_mipmap_limit", j::Value::make_int(0));
                } else {
                    cfg.set("render_scale_setting", j::Value::make_double(1.0));
                    cfg.set("lod_bias_setting", j::Value::make_double(0.8));
                    cfg.set("global_texture_mipmap_limit", j::Value::make_int(0));
                }

                if (winu::write_file_bytes(df, j::dump(cfg, false))) {
                    log("[ROB-OPT] OK: Updated " + winu::wide_to_utf8(df.filename().wstring()) + " [" + prof_name + " | " + res_text + " | Uncapped FPS, VSync Off, UI Blur Off | VRAM budget " + std::to_string(budget_mb) + "MB (detected " + std::to_string(vram_mb) + "MB)]");
                }
            } catch (const std::exception& ex) {
                log(std::string("[ROB-OPT] ERROR parsing settings JSON: ") + ex.what());
            }
        }

        if (winu::reg_key_exists(HKEY_CURRENT_USER, kUnityRegPath)) {
            bool is_native = (res_w == nat_w && res_h == nat_h);
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Width_h182942802", static_cast<DWORD>(res_w));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Height_h2627697771", static_cast<DWORD>(res_h));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Window Width_h2524650974", static_cast<DWORD>(res_w));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Window Height_h1684712807", static_cast<DWORD>(res_h));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254", is_native ? 1u : 0u);
            if (target_hz > 0) {
                winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager RefreshRate Numerator_h3473131500", static_cast<DWORD>(target_hz) * 1000u);
                winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager RefreshRate Denominator_h3597814599", 1000u);
            }
            DWORD fs_mode = use_exclusive_fs ? 0 : 1;
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806", fs_mode);
            log("[ROB-OPT] OK: Set Unity " + res_text + " @ " + std::to_string(target_hz) + "Hz " + (use_exclusive_fs ? "Exclusive Fullscreen" : "Borderless Fullscreen") + " (UseNative=" + (is_native ? "1" : "0") + ").");
        }
    }

    clear_old_steam_launch_wrapper(steam_userdata, backup_dir, steam_running, log);
    log("[ROB-OPT] OK: One-time optimization complete (no per-launch hook needed).");
}

void apply_user_optimization(Profile prof, const fs::path& backup_root, const LogFn& log) {
    UserOptions opts;
    opts.profile = prof;
    apply_user_optimization(opts, backup_root, log);
}

} // namespace robopt
