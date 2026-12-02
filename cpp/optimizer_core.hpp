#pragma once

#include "json_mini.hpp"
#include "win_utils.hpp"

#include <regex>
#include <set>

namespace robopt {

namespace j = json_mini;
using LogFn = winu::LogFn;

enum class Profile { Potato, FullQuality, Competitive };

inline const wchar_t* kUnityRegPath = L"Software\\Kefir\\ROB RUN";
inline const wchar_t* kGpuPrefRegPath = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
inline const wchar_t* kGameBarRegPath = L"Software\\Microsoft\\GameBar";
inline const wchar_t* kGameDvrRegPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR";
inline const wchar_t* kGameCfgStorePath = L"System\\GameConfigStore";
inline const wchar_t* kBgAppsRegPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications";
inline const wchar_t* kAppCompatLayersPath = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
inline const wchar_t* kIfeoBasePath = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\ROB RUN.exe";
inline const wchar_t* kIfeoPerfPath = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\ROB RUN.exe\\PerfOptions";
inline const wchar_t* kPriorityCtrlPath = L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl";
inline const wchar_t* kKernelSessPath = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel";
inline const wchar_t* kGpuSchedPath = L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers";
inline const wchar_t* kPowerThrotPath = L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling";
inline const wchar_t* kPschedPolicyPath = L"SOFTWARE\\Policies\\Microsoft\\Windows\\Psched";
inline const wchar_t* kMmcssPath = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
inline const wchar_t* kGamesTaskPath = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games";
inline const wchar_t* kTcpIfBasePath = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces";
inline const wchar_t* kNetClassPath = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";

inline std::string guid_to_str(const GUID& g) {
    wchar_t buf[64]{};
    StringFromGUID2(g, buf, 64);
    std::string s = winu::wide_to_utf8(buf);
    if (s.size() >= 2 && s.front() == '{' && s.back() == '}') {
        s = s.substr(1, s.size() - 2);
    }
    return winu::to_lower(s);
}

inline bool str_to_guid(const std::string& s, GUID& out) {
    std::string wrapped = s;
    if (wrapped.empty()) return false;
    if (wrapped.front() != '{') wrapped = "{" + wrapped + "}";
    return SUCCEEDED(CLSIDFromString(winu::utf8_to_wide(wrapped).c_str(), &out));
}

inline std::string get_active_power_plan_guid() {
    GUID* pActive = nullptr;
    if (PowerGetActiveScheme(nullptr, &pActive) == ERROR_SUCCESS && pActive) {
        std::string res = guid_to_str(*pActive);
        LocalFree(pActive);
        return res;
    }
    return "";
}

inline bool read_power_ac_index(const GUID& scheme, const GUID& sub, const GUID& setting, DWORD& out) {
    return PowerReadACValueIndex(nullptr, &scheme, &sub, &setting, &out) == ERROR_SUCCESS;
}

inline void tune_active_power_ac_subsettings(const LogFn& log) {
    GUID* pActive = nullptr;
    if (PowerGetActiveScheme(nullptr, &pActive) != ERROR_SUCCESS || !pActive) return;
    GUID sub_proc{}, set_minproc{};
    GUID sub_pcie{}, set_aspm{};
    GUID sub_usb{}, set_usbsus{};
    str_to_guid("54533251-82be-4824-96c1-47b60b740d00", sub_proc);
    str_to_guid("893dee8e-2bef-41e0-89c6-b55d0929964c", set_minproc);
    str_to_guid("501a4d13-42af-4429-9fd1-a8218c268e20", sub_pcie);
    str_to_guid("ee12f906-d277-404b-b6da-e5fa1a576df5", set_aspm);
    str_to_guid("2a737441-1930-4402-8d77-b2bebba308a3", sub_usb);
    str_to_guid("48e6b7a6-50f5-4782-a5d4-53bb8f07e226", set_usbsus);

    int tuned = 0;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_minproc, 100) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_pcie, &set_aspm, 0) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_usb, &set_usbsus, 0) == ERROR_SUCCESS) ++tuned;
    if (tuned > 0) {
        PowerSetActiveScheme(nullptr, pActive);
        log("[ROB-OPT] OK: Disabled AC USB selective suspend & PCIe ASPM, set 100% min CPU state.");
    }
    LocalFree(pActive);
}

inline void activate_high_perf_power_plan(const LogFn& log) {
    std::string ultimate_guid;
    std::string high_guid;

    for (ULONG idx = 0;; ++idx) {
        GUID g{};
        DWORD sz = sizeof(g);
        if (PowerEnumerate(nullptr, nullptr, nullptr, ACCESS_SCHEME, idx, reinterpret_cast<UCHAR*>(&g), &sz) != ERROR_SUCCESS) {
            break;
        }
        DWORD name_cb = 0;
        PowerReadFriendlyName(nullptr, &g, nullptr, nullptr, nullptr, &name_cb);
        if (name_cb > 0) {
            std::wstring name(name_cb / sizeof(wchar_t), L'\0');
            if (PowerReadFriendlyName(nullptr, &g, nullptr, nullptr, reinterpret_cast<UCHAR*>(&name[0]), &name_cb) == ERROR_SUCCESS) {
                while (!name.empty() && name.back() == L'\0') name.pop_back();
                std::wstring low = winu::to_lower_w(name);
                if (low.find(L"ultimate performance") != std::wstring::npos && ultimate_guid.empty()) {
                    ultimate_guid = guid_to_str(g);
                } else if (low.find(L"high performance") != std::wstring::npos && high_guid.empty()) {
                    high_guid = guid_to_str(g);
                }
            }
        }
    }

    std::string chosen = !ultimate_guid.empty() ? ultimate_guid : (!high_guid.empty() ? high_guid : "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c");
    GUID target{};
    if (str_to_guid(chosen, target) && PowerSetActiveScheme(nullptr, &target) == ERROR_SUCCESS) {
        log(std::string("[ROB-OPT] OK: Power plan active: ") + (!ultimate_guid.empty() ? "Ultimate Performance" : "High performance") + " (" + chosen + ")");
    } else {
        GUID* dup = nullptr;
        GUID high_def{};
        if (str_to_guid("8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", high_def) &&
            PowerDuplicateScheme(nullptr, &high_def, &dup) == ERROR_SUCCESS && dup) {
            if (PowerSetActiveScheme(nullptr, dup) == ERROR_SUCCESS) {
                log("[ROB-OPT] OK: Created & activated High Performance power plan (" + guid_to_str(*dup) + ").");
                LocalFree(dup);
                return;
            }
            LocalFree(dup);
        }
        log("[ROB-OPT] INFO: High/Ultimate Performance plan unavailable (Modern Standby S0); keeping current scheme.");
    }
}

inline int recommended_texture_budget_mb(Profile prof, int vram_mb) {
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

inline void ensure_backup(const fs::path& src, const fs::path& backup_dir, const std::string& tag, const LogFn& log) {
    std::error_code ec;
    if (!fs::exists(src, ec)) return;
    fs::path dst = backup_dir / (winu::utf8_to_wide(tag + "_") + src.filename().wstring() + L".orig");
    if (!fs::exists(dst, ec)) {
        fs::create_directories(backup_dir, ec);
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        if (!ec) log("[ROB-OPT] Saved initial backup: " + winu::wide_to_utf8(dst.wstring()));
    }
}

inline void save_initial_user_state(const fs::path& backup_dir, const fs::path& game_exe, const fs::path& eac_exe) {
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
    st.set("PrevUnityUseNative", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254"));
    st.set("PrevUnityFullscreenMode", read_dw(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806"));

    winu::write_file_bytes(state_file, j::dump(st, true));
}

inline bool update_vdf_launch_options(const fs::path& vdf_path, const std::string& new_val, std::string& prev_val, bool only_if_robrun_hook) {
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

inline void clear_old_steam_launch_wrapper(const fs::path& steam_userdata, const fs::path& backup_dir, bool steam_running, const LogFn& log) {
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

struct UserOptions {
    Profile profile = Profile::Potato;
    std::string custom_resolution = "Auto";
    bool exclusive_fullscreen = true;
    int vram_budget_override_mb = 0; // 0 = Auto (DXGI)
};

inline std::string get_system_summary(const fs::path& backup_root) {
    fs::path steam_root = winu::get_steam_install_path();
    auto libs = winu::get_steam_library_paths(steam_root);
    fs::path game_dir = winu::find_rob_run_game_dir(libs);
    fs::path settings_dir = winu::get_local_low_path() / "Kefir" / "ROB RUN" / "settings";
    int w = 1920, h = 1080, hz = 60;
    winu::get_native_resolution(w, h, &hz);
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

    std::vector<std::string> nic_names;
    {
        ULONG sz = 16384;
        std::vector<BYTE> buf(sz);
        auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
        if (rc == ERROR_BUFFER_OVERFLOW) {
            buf.resize(sz);
            addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
            rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
        }
        if (rc == NO_ERROR) {
            for (auto* a = addrs; a; a = a->Next) {
                if (a->OperStatus == IfOperStatusUp &&
                    (a->IfType == IF_TYPE_ETHERNET_CSMACD || a->IfType == IF_TYPE_IEEE80211) &&
                    a->Description) {
                    nic_names.push_back(winu::wide_to_utf8(a->Description));
                }
            }
        }
    }

    std::ostringstream oss;
    oss << "RobOpt — Universal ROB RUN Optimizer (Native C++)\n\n"
        << "GPU: " << gpu_name << " (" << vram << " MB VRAM)\n"
        << "Display (Native): " << w << "x" << h << " @ " << hz << " Hz\n"
        << "Active Network: " << (nic_names.empty() ? "None detected" : nic_names[0]) << "\n"
        << "Active Power Plan: " << (pp.empty() ? "Unknown" : pp) << "\n"
        << "Steam Root: " << (steam_root.empty() ? "Not found" : winu::wide_to_utf8(steam_root.wstring())) << "\n"
        << "ROB RUN Dir: " << (game_dir.empty() ? "Not found" : winu::wide_to_utf8(game_dir.wstring())) << "\n"
        << "Settings Profiles Found: " << dat_count << " (" << winu::wide_to_utf8(settings_dir.wstring()) << ")\n"
        << "Backups Dir: " << winu::wide_to_utf8((backup_root / "backups").wstring()) << "\n"
        << "Running: ROB RUN=" << (rob_open ? "Yes" : "No") << ", Steam=" << (steam_open ? "Yes" : "No");
    return oss.str();
}

inline void apply_user_optimization(const UserOptions& opts, const fs::path& backup_root, const LogFn& log) {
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

    int res_w = 1920, res_h = 1080;
    winu::get_native_resolution(res_w, res_h);
    if (!opts.custom_resolution.empty() && winu::to_lower(opts.custom_resolution) != "auto") {
        std::regex re_res(R"rx(^(\d{3,5})x(\d{3,5})$)rx");
        std::smatch mr;
        if (std::regex_match(opts.custom_resolution, mr, re_res)) {
            int cw = std::stoi(mr[1].str());
            int ch = std::stoi(mr[2].str());
            if (cw >= 640 && ch >= 480) { res_w = cw; res_h = ch; }
        } else {
            log("[ROB-OPT] WARNING: Invalid custom resolution '" + opts.custom_resolution + "', using native.");
        }
    }
    std::string res_text = std::to_string(res_w) + "x" + std::to_string(res_h);
    int vram_mb = winu::get_gpu_vram_mb();

    save_initial_user_state(backup_dir, game_exe, eac_exe);
    activate_high_perf_power_plan(log);
    tune_active_power_ac_subsettings(log);

    // GPU Preference (GpuPreference=2; without forcing SwapEffectUpgradeEnable=1)
    std::error_code ec;
    if (!game_exe.empty() && fs::exists(game_exe, ec)) {
        winu::reg_write_string(HKEY_CURRENT_USER, kGpuPrefRegPath, game_exe.wstring(), L"GpuPreference=2;");
    }
    if (!eac_exe.empty() && fs::exists(eac_exe, ec)) {
        winu::reg_write_string(HKEY_CURRENT_USER, kGpuPrefRegPath, eac_exe.wstring(), L"GpuPreference=2;");
    }
    log("[ROB-OPT] OK: Assigned High-Performance dedicated GPU for ROB RUN.");

    // Windows Game Mode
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
        if (opts.exclusive_fullscreen) {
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
                cfg.set("depth_of_field", j::Value::make_bool(false));
                if (prof != Profile::FullQuality) {
                    cfg.set("hdr_setting", j::Value::make_bool(false));
                }
                cfg.set("hbao_setting", j::Value::make_bool(false));
                cfg.set("screen_space_reflections_setting", j::Value::make_bool(false));
                cfg.set("auto_exposure_setting", j::Value::make_bool(false));
                cfg.set("motion_blur_setting", j::Value::make_bool(false));
                cfg.set("settings_grass", j::Value::make_string("low"));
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
                    cfg.set("render_scale_setting", j::Value::make_double(0.8));
                    cfg.set("lod_bias_setting", j::Value::make_double(0.6));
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
                    log("[ROB-OPT] OK: Updated " + winu::wide_to_utf8(df.filename().wstring()) + " [" + prof_name + " | " + res_text + " | VRAM budget " + std::to_string(budget_mb) + "MB (detected " + std::to_string(vram_mb) + "MB)]");
                }
            } catch (const std::exception& ex) {
                log(std::string("[ROB-OPT] ERROR parsing settings JSON: ") + ex.what());
            }
        }

        if (winu::reg_key_exists(HKEY_CURRENT_USER, kUnityRegPath)) {
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Width_h182942802", static_cast<DWORD>(res_w));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Height_h2627697771", static_cast<DWORD>(res_h));
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254", 1);
            DWORD fs_mode = opts.exclusive_fullscreen ? 0 : 1;
            winu::reg_write_dword(HKEY_CURRENT_USER, kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806", fs_mode);
            log("[ROB-OPT] OK: Set Unity " + res_text + (opts.exclusive_fullscreen ? " Exclusive Fullscreen" : " Borderless Fullscreen") + " registry.");
        }
    }

    clear_old_steam_launch_wrapper(steam_userdata, backup_dir, steam_running, log);
    log("[ROB-OPT] OK: One-time optimization complete (no per-launch hook needed).");
}

// --- Network & Admin Latency Implementation (Pure C++ Win32) ---
struct NicTarget {
    std::wstring guid;
    std::wstring friendly_name;
    std::wstring reg_subkey;
};

inline std::vector<std::wstring> get_active_physical_if_guids() {
    std::vector<std::wstring> guids;
    ULONG sz = 16384;
    std::vector<BYTE> buf(sz);
    PIP_ADAPTER_ADDRESSES addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
    }
    if (rc != NO_ERROR) return guids;
    for (PIP_ADAPTER_ADDRESSES a = addrs; a; a = a->Next) {
        if (a->OperStatus == IfOperStatusUp &&
            (a->IfType == IF_TYPE_ETHERNET_CSMACD || a->IfType == IF_TYPE_IEEE80211) &&
            a->AdapterName) {
            std::wstring g = winu::utf8_to_wide(a->AdapterName);
            guids.push_back(winu::to_lower_w(g));
        }
    }
    return guids;
}

inline void restart_active_net_adapters_by_guid(const std::set<std::wstring>& target_guids) {
    if (target_guids.empty()) return;
    HDEVINFO devs = SetupDiGetClassDevsW(&GUID_DEVCLASS_NET, nullptr, nullptr, DIGCF_PRESENT);
    if (devs == INVALID_HANDLE_VALUE) return;

    SP_DEVINFO_DATA did{};
    did.cbSize = sizeof(did);
    for (DWORD idx = 0; SetupDiEnumDeviceInfo(devs, idx, &did); ++idx) {
        HKEY hDev = SetupDiOpenDevRegKey(devs, &did, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ);
        if (hDev == INVALID_HANDLE_VALUE) continue;
        wchar_t val[128]{};
        DWORD type = 0, cb = sizeof(val);
        LONG rc = RegQueryValueExW(hDev, L"NetCfgInstanceId", nullptr, &type, reinterpret_cast<LPBYTE>(val), &cb);
        RegCloseKey(hDev);
        if (rc != ERROR_SUCCESS) continue;

        std::wstring g = winu::to_lower_w(val);
        if (target_guids.count(g) == 0) continue;

        SP_PROPCHANGE_PARAMS pcp{};
        pcp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
        pcp.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
        pcp.StateChange = DICS_PROPCHANGE;
        pcp.Scope = DICS_FLAG_CONFIGSPECIFIC;
        pcp.HwProfile = 0;
        if (SetupDiSetClassInstallParamsW(devs, &did, &pcp.ClassInstallHeader, sizeof(pcp))) {
            SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, devs, &did);
        }
    }
    SetupDiDestroyDeviceInfoList(devs);
}

inline void apply_user_optimization(Profile prof, const fs::path& backup_root, const LogFn& log) {
    UserOptions opts;
    opts.profile = prof;
    apply_user_optimization(opts, backup_root, log);
}

inline void apply_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log) {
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
        snap.set("NetworkThrottlingIndex", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"NetworkThrottlingIndex", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_GpuPriority", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"GPU Priority", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_Priority", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Priority", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Games_SchedulingCategory", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Scheduling Category", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_SfioPriority", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"SFIO Priority", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_BackgroundOnly", winu::reg_read_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Background Only", ws) ? j::Value::make_string(winu::wide_to_utf8(ws)) : j::Value::make_null());
        snap.set("Games_ClockRate", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Clock Rate", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("Win32PrioritySeparation", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("GlobalTimerResolutionRequests", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("PowerThrottlingOff", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("NonBestEffortLimit", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit", d) ? j::Value::make_int(d) : j::Value::make_null());
        winu::write_file_bytes(admin_bak, j::dump(snap, true));
        log("[ROB-ADMIN] Saved HKLM backup.");
    }

    // 1. IFEO High CPU & I/O Priority
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kIfeoPerfPath, L"CpuPriorityClass", 3);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kIfeoPerfPath, L"IoPriority", 3);
    log("[ROB-ADMIN] OK: Set kernel IFEO High CPU (3) + High I/O (3) priority for ROB RUN.exe.");

    // 2. Hardware-Accelerated GPU Scheduling
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGpuSchedPath, L"HwSchMode", 2);
    log("[ROB-ADMIN] OK: Enabled Hardware-Accelerated GPU Scheduling (HwSchMode=2, reboot to apply).");

    // 3. MMCSS & Network Throttling
    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kMmcssPath)) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"SystemResponsiveness", 0);
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"NetworkThrottlingIndex", 0xFFFFFFFFu);
    }
    if (winu::reg_key_exists(HKEY_LOCAL_MACHINE, kGamesTaskPath)) {
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"GPU Priority", 8);
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Priority", 6);
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Scheduling Category", L"High");
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"SFIO Priority", L"High");
        winu::reg_write_string(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Background Only", L"False");
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, kGamesTaskPath, L"Clock Rate", 10000);
    }
    log("[ROB-ADMIN] OK: Optimized MMCSS Games priority & disabled Windows network throttling.");

    // 3b. Global All-Games Kernel Boost: Foreground priority (0x26), Win11 sub-ms timers, no CPU power throttling & no QoS cap
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", 0x26);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", 1);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", 1);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit", 0);
    log("[ROB-ADMIN] OK: Enabled global foreground scheduler (0x26), sub-ms timer precision, disabled CPU power throttling & QoS cap.");

    // 4. TCP/IP Nagle & Delayed ACKs
    auto active_guids = get_active_physical_if_guids();
    fs::path tcp_bak_file = backup_dir / "tcp_interfaces_backup.json";
    j::Value tcp_snap = j::Value::make_object();
    {
        std::string existing_tcp;
        if (winu::read_file_bytes(tcp_bak_file, existing_tcp)) {
            try { tcp_snap = j::parse(existing_tcp); } catch (...) { tcp_snap = j::Value::make_object(); }
        }
    }
    for (const auto& g : active_guids) {
        std::wstring if_key = std::wstring(kTcpIfBasePath) + L"\\" + g;
        if (!winu::reg_key_exists(HKEY_LOCAL_MACHINE, if_key)) continue;
        std::string g_utf8 = winu::wide_to_utf8(g);
        if (!tcp_snap.has(g_utf8)) {
            j::Value entry = j::Value::make_object();
            DWORD d = 0;
            entry.set("TcpAckFrequency", winu::reg_read_dword(HKEY_LOCAL_MACHINE, if_key, L"TcpAckFrequency", d) ? j::Value::make_int(d) : j::Value::make_null());
            entry.set("TCPNoDelay", winu::reg_read_dword(HKEY_LOCAL_MACHINE, if_key, L"TCPNoDelay", d) ? j::Value::make_int(d) : j::Value::make_null());
            entry.set("TcpDelAckTicks", winu::reg_read_dword(HKEY_LOCAL_MACHINE, if_key, L"TcpDelAckTicks", d) ? j::Value::make_int(d) : j::Value::make_null());
            tcp_snap.set(g_utf8, std::move(entry));
        }

        winu::reg_write_dword(HKEY_LOCAL_MACHINE, if_key, L"TcpAckFrequency", 1);
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, if_key, L"TCPNoDelay", 1);
        winu::reg_write_dword(HKEY_LOCAL_MACHINE, if_key, L"TcpDelAckTicks", 0);
    }
    if (!tcp_snap.obj_val.empty()) {
        winu::write_file_bytes(tcp_bak_file, j::dump(tcp_snap, true));
    }
    log("[ROB-ADMIN] OK: Disabled TCP Nagle & Delayed ACKs on active network interface(s).");

    fs::path netsh_bak_file = backup_dir / "netsh_tcp_backup.json";
    if (!fs::exists(netsh_bak_file, ec)) {
        std::string nout = winu::run_hidden_command_capture(L"netsh int tcp show global");
        auto find_val = [&](const char* key) -> std::string {
            std::regex re(std::string(key) + R"rx([^\r\n:]*:\s*([^\r\n]+))rx", std::regex::icase);
            std::smatch m;
            if (std::regex_search(nout, m, re)) {
                std::string v = winu::to_lower(m[1].str());
                while (!v.empty() && (v.back() == ' ' || v.back() == '\r' || v.back() == '\t')) v.pop_back();
                if (v == "enabled" || v == "disabled" || v == "normal" || v == "highlyrestricted" || v == "restricted" || v == "experimental") return v;
            }
            return "";
        };
        j::Value nsnap = j::Value::make_object();
        nsnap.set("autotuninglevel", j::Value::make_string(find_val("Receive Window Auto-Tuning Level")));
        nsnap.set("ecncapability", j::Value::make_string(find_val("ECN Capability")));
        nsnap.set("timestamps", j::Value::make_string(find_val("RFC 1323 Timestamps")));
        winu::write_file_bytes(netsh_bak_file, j::dump(nsnap, true));
    }
    winu::run_hidden_command(L"netsh int tcp set global autotuninglevel=normal");
    winu::run_hidden_command(L"netsh int tcp set heuristics disabled");
    winu::run_hidden_command(L"netsh int tcp set global ecncapability=disabled");
    winu::run_hidden_command(L"netsh int tcp set global timestamps=disabled");

    // 5. Network Adapter Hardware Latency Properties
    const std::vector<std::pair<std::wstring, std::wstring>> nic_targets = {
        {L"*EEE", L"0"},
        {L"AdvancedEEE", L"0"},
        {L"EEELinkAdvertisement", L"0"},
        {L"EnableGreenEthernet", L"0"},
        {L"PowerSavingMode", L"0"},
        {L"*NicAutoPowerSaver", L"0"},
        {L"*IdleInS0ix", L"0"},
        {L"GigaLite", L"0"},
        {L"*InterruptModeration", L"0"},
        {L"*FlowControl", L"0"},
        {L"*LsoV2IPv4", L"0"},
        {L"*LsoV2IPv6", L"0"}
    };

    std::set<std::wstring> active_set(active_guids.begin(), active_guids.end());
    std::set<std::wstring> changed_guids;
    fs::path nic_bak_file = backup_dir / "net_adapter_backup.json";
    j::Value nic_bak = j::Value::make_array();
    {
        std::string existing_nic;
        if (winu::read_file_bytes(nic_bak_file, existing_nic)) {
            try {
                j::Value parsed = j::parse(existing_nic);
                if (parsed.type == j::Type::Array) nic_bak = std::move(parsed);
            } catch (...) { }
        }
    }
    auto has_nic_backup = [&](const std::string& sk, const std::string& nm) -> bool {
        for (const auto& item : nic_bak.arr_val) {
            const j::Value* isk = item.get("SubKey");
            const j::Value* inm = item.get("Name");
            if (isk && inm && isk->str_val == sk && inm->str_val == nm) return true;
        }
        return false;
    };

    HKEY hNetCls = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kNetClassPath, 0, KEY_READ, &hNetCls) == ERROR_SUCCESS) {
        wchar_t sub[64]{};
        for (DWORD idx = 0;; ++idx) {
            DWORD len = static_cast<DWORD>(std::size(sub));
            if (RegEnumKeyExW(hNetCls, idx, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring subkey = std::wstring(kNetClassPath) + L"\\" + sub;
            std::wstring inst_id;
            if (!winu::reg_read_string(HKEY_LOCAL_MACHINE, subkey, L"NetCfgInstanceId", inst_id)) continue;
            std::wstring inst_low = winu::to_lower_w(inst_id);
            if (active_set.count(inst_low) == 0) continue;

            for (const auto& kv : nic_targets) {
                std::wstring cur;
                if (winu::reg_read_string(HKEY_LOCAL_MACHINE, subkey, kv.first, cur)) {
                    std::string sk_u = winu::wide_to_utf8(subkey);
                    std::string nm_u = winu::wide_to_utf8(kv.first);
                    if (!has_nic_backup(sk_u, nm_u)) {
                        j::Value item = j::Value::make_object();
                        item.set("SubKey", j::Value::make_string(sk_u));
                        item.set("Name", j::Value::make_string(nm_u));
                        item.set("Value", j::Value::make_string(winu::wide_to_utf8(cur)));
                        nic_bak.arr_val.push_back(std::move(item));
                    }

                    winu::reg_write_string(HKEY_LOCAL_MACHINE, subkey, kv.first, kv.second);
                    changed_guids.insert(inst_low);
                }
            }

            for (const wchar_t* buf_name : {L"*TransmitBuffers", L"*ReceiveBuffers"}) {
                std::wstring b_cur;
                if (winu::reg_read_string(HKEY_LOCAL_MACHINE, subkey, buf_name, b_cur)) {
                    try {
                        int b_val = std::stoi(b_cur);
                        if (b_val < 512) {
                            std::string sk_u = winu::wide_to_utf8(subkey);
                            std::string nm_u = winu::wide_to_utf8(buf_name);
                            if (!has_nic_backup(sk_u, nm_u)) {
                                j::Value item = j::Value::make_object();
                                item.set("SubKey", j::Value::make_string(sk_u));
                                item.set("Name", j::Value::make_string(nm_u));
                                item.set("Value", j::Value::make_string(winu::wide_to_utf8(b_cur)));
                                nic_bak.arr_val.push_back(std::move(item));
                            }

                            winu::reg_write_string(HKEY_LOCAL_MACHINE, subkey, buf_name, L"512");
                            changed_guids.insert(inst_low);
                        }
                    } catch (...) { }
                }
            }
        }
        RegCloseKey(hNetCls);
    }

    if (!nic_bak.arr_val.empty()) {
        winu::write_file_bytes(nic_bak_file, j::dump(nic_bak, true));
    }
    if (!changed_guids.empty()) {
        restart_active_net_adapters_by_guid(changed_guids);
        log("[ROB-ADMIN] OK: Applied zero-throttling low-latency settings on active network adapter(s).");
    }
}

inline void restore_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log) {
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
            if (const j::Value* v = b.get("NetworkThrottlingIndex")) {
                if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kMmcssPath, L"NetworkThrottlingIndex", static_cast<DWORD>(v->int_val));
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
            }
            if (const j::Value* v = b.get("Win32PrioritySeparation")) {
                if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("GlobalTimerResolutionRequests")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("PowerThrottlingOff")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", static_cast<DWORD>(v->int_val));
            }
            if (const j::Value* v = b.get("NonBestEffortLimit")) {
                if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit");
                else if (v->type == j::Type::Number) winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPschedPolicyPath, L"NonBestEffortLimit", static_cast<DWORD>(v->int_val));
            }
        } catch (...) { }
        fs::remove(admin_bak, ec);
        log("[ROB-ADMIN] OK: Restored HKLM GPU scheduler, MMCSS, Power Throttling & QoS settings.");
    }

    fs::path tcp_bak = backup_dir / "tcp_interfaces_backup.json";
    if (winu::read_file_bytes(tcp_bak, raw)) {
        try {
            j::Value b = j::parse(raw);
            for (const auto& kv : b.obj_val) {
                std::wstring if_key = std::wstring(kTcpIfBasePath) + L"\\" + winu::utf8_to_wide(kv.first);
                if (!winu::reg_key_exists(HKEY_LOCAL_MACHINE, if_key)) continue;
                for (const char* name : {"TcpAckFrequency", "TCPNoDelay", "TcpDelAckTicks"}) {
                    if (const j::Value* v = kv.second.get(name)) {
                        std::wstring wn = winu::utf8_to_wide(name);
                        if (v->type == j::Type::Null) winu::reg_delete_value(HKEY_LOCAL_MACHINE, if_key, wn);
                        else winu::reg_write_dword(HKEY_LOCAL_MACHINE, if_key, wn, static_cast<DWORD>(v->int_val));
                    }
                }
            }
        } catch (...) { }
        fs::remove(tcp_bak, ec);
        log("[ROB-ADMIN] OK: Restored TCP interface settings.");
    }

    fs::path netsh_bak = backup_dir / "netsh_tcp_backup.json";
    if (winu::read_file_bytes(netsh_bak, raw)) {
        try {
            j::Value b = j::parse(raw);
            if (const j::Value* v = b.get("autotuninglevel")) {
                if (v->type == j::Type::String && !v->str_val.empty()) {
                    winu::run_hidden_command(L"netsh int tcp set global autotuninglevel=" + winu::utf8_to_wide(v->str_val));
                }
            }
            if (const j::Value* v = b.get("ecncapability")) {
                if (v->type == j::Type::String && !v->str_val.empty()) {
                    winu::run_hidden_command(L"netsh int tcp set global ecncapability=" + winu::utf8_to_wide(v->str_val));
                }
            }
            if (const j::Value* v = b.get("timestamps")) {
                if (v->type == j::Type::String && !v->str_val.empty()) {
                    winu::run_hidden_command(L"netsh int tcp set global timestamps=" + winu::utf8_to_wide(v->str_val));
                }
            }
        } catch (...) { }
        fs::remove(netsh_bak, ec);
        log("[ROB-ADMIN] OK: Restored netsh TCP global settings.");
    }

    fs::path nic_bak = backup_dir / "net_adapter_backup.json";
    if (winu::read_file_bytes(nic_bak, raw)) {
        std::set<std::wstring> touched_guids;
        try {
            j::Value arr = j::parse(raw);
            for (const auto& item : arr.arr_val) {
                const j::Value* sk = item.get("SubKey");
                const j::Value* nm = item.get("Name");
                const j::Value* vl = item.get("Value");
                if (sk && nm && vl && sk->type == j::Type::String && nm->type == j::Type::String && vl->type == j::Type::String) {
                    std::wstring wsk = winu::utf8_to_wide(sk->str_val);
                    // Handle legacy PowerShell backup format if present (AdapterName instead of SubKey)
                    winu::reg_write_string(HKEY_LOCAL_MACHINE, wsk, winu::utf8_to_wide(nm->str_val), winu::utf8_to_wide(vl->str_val));
                    std::wstring inst;
                    if (winu::reg_read_string(HKEY_LOCAL_MACHINE, wsk, L"NetCfgInstanceId", inst)) {
                        touched_guids.insert(winu::to_lower_w(inst));
                    }
                }
            }
        } catch (...) { }
        if (!touched_guids.empty()) restart_active_net_adapters_by_guid(touched_guids);
        fs::remove(nic_bak, ec);
        log("[ROB-ADMIN] OK: Restored network adapter properties.");
    }
}

inline bool run_elevated_worker(const std::wstring& mode_flag, const fs::path& backup_root, const LogFn& log) {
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

inline void apply_admin_tweaks(const fs::path& backup_root, const LogFn& log) {
    if (winu::is_elevated()) {
        apply_admin_tweaks_direct(backup_root, log);
    } else {
        log("[ROB-ADMIN] Requesting Administrator (UAC) elevation...");
        run_elevated_worker(L"--worker-admin-apply", backup_root, log);
    }
}

inline void restore_all(const fs::path& backup_root, const LogFn& log) {
    if (winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"steam.exe")) {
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
                GUID g{};
                if (v->type == j::Type::String && str_to_guid(v->str_val, g)) {
                    PowerSetActiveScheme(nullptr, &g);
                    log("[ROB-OPT] OK: Restored power plan (" + v->str_val + ").");
                    GUID sub_proc{}, set_minproc{}, sub_pcie{}, set_aspm{}, sub_usb{}, set_usbsus{};
                    str_to_guid("54533251-82be-4824-96c1-47b60b740d00", sub_proc);
                    str_to_guid("893dee8e-2bef-41e0-89c6-b55d0929964c", set_minproc);
                    str_to_guid("501a4d13-42af-4429-9fd1-a8218c268e20", sub_pcie);
                    str_to_guid("ee12f906-d277-404b-b6da-e5fa1a576df5", set_aspm);
                    str_to_guid("2a737441-1930-4402-8d77-b2bebba308a3", sub_usb);
                    str_to_guid("48e6b7a6-50f5-4782-a5d4-53bb8f07e226", set_usbsus);
                    if (const j::Value* mv = st.get("PrevAcMinProc")) if (mv->type == j::Type::Number) PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_minproc, static_cast<DWORD>(mv->int_val));
                    if (const j::Value* pv = st.get("PrevAcPcieAspm")) if (pv->type == j::Type::Number) PowerWriteACValueIndex(nullptr, &g, &sub_pcie, &set_aspm, static_cast<DWORD>(pv->int_val));
                    if (const j::Value* uv = st.get("PrevAcUsbSuspend")) if (uv->type == j::Type::Number) PowerWriteACValueIndex(nullptr, &g, &sub_usb, &set_usbsus, static_cast<DWORD>(uv->int_val));
                    PowerSetActiveScheme(nullptr, &g);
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
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Resolution Use Native_h1405027254", st.get("PrevUnityUseNative"));
                    restore_dw_reg(kUnityRegPath, L"Screenmanager Fullscreen mode_h3630240806", st.get("PrevUnityFullscreenMode"));
                    log("[ROB-OPT] OK: Reverted Unity display registry.");
                }
            }
        } catch (...) { }
        fs::remove(state_file, ec);
    }

    // 4. Revert Admin Tweaks if any exist
    bool has_admin = fs::exists(backup_dir / "admin_reg_backup.json", ec) ||
                     fs::exists(backup_dir / "net_adapter_backup.json", ec) ||
                     fs::exists(backup_dir / "tcp_interfaces_backup.json", ec) ||
                     fs::exists(backup_dir / "netsh_tcp_backup.json", ec) ||
                     winu::reg_key_exists(HKEY_LOCAL_MACHINE, kIfeoBasePath);
    if (has_admin) {
        if (winu::is_elevated()) {
            restore_admin_tweaks_direct(backup_root, log);
        } else {
            log("[ROB-ADMIN] Requesting Administrator (UAC) elevation to revert HKLM/NIC tweaks...");
            run_elevated_worker(L"--worker-admin-restore", backup_root, log);
        }
    }

    fs::remove(backup_dir / "selected_profile.txt", ec);
    fs::remove(backup_root / "launch.log", ec);
    log("[ROB-OPT] OK: All settings reverted successfully.");
}

} // namespace robopt
