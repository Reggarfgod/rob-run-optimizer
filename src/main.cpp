#include "common/win_utils.hpp"
#include "optimizer/game_optimizer.hpp"
#include "optimizer/profiles.hpp"
#include "optimizer/restore_manager.hpp"
#include "optimizer/system_network.hpp"
#include "ui/main_window.hpp"

#include <commctrl.h>
#include <cstdio>
#include <string>

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        using FnDpi = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<FnDpi>(reinterpret_cast<void*>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        if (fn) fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    if (argc >= 3 && (std::wstring(argv[1]) == L"--worker-admin-apply" ||
                       std::wstring(argv[1]) == L"--worker-admin-restore" ||
                       std::wstring(argv[1]) == L"--worker-net-reset")) {
        fs::path broot(argv[2]);
        fs::path log_file = broot / "backups" / "admin_worker.log";
        std::string collected;
        auto wlog = [&](const std::string& m) { collected += m + "\r\n"; };
        if (std::wstring(argv[1]) == L"--worker-admin-apply") {
            robopt::apply_admin_tweaks_direct(broot, wlog);
        } else if (std::wstring(argv[1]) == L"--worker-admin-restore") {
            robopt::restore_admin_tweaks_direct(broot, wlog);
        } else {
            robopt::reset_network_defaults_direct(broot, wlog);
        }
        winu::write_file_bytes(log_file, collected);
        LocalFree(argv);
        CoUninitialize();
        return 0;
    }

    fs::path backup_root = winu::resolve_writable_backup_root();

    if (argc >= 2) {
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* fp = nullptr;
            freopen_s(&fp, "CONOUT$", "w", stdout);
        }
        auto cli_log = [](const std::string& m) {
            std::printf("%s\n", m.c_str());
            std::fflush(stdout);
            OutputDebugStringA((m + "\n").c_str());
        };

        bool has_4x3_on = false;
        bool has_4x3_off = false;
        bool has_admin = false;
        bool has_restore = false;
        bool has_net_reset = false;
        bool has_display_native = false;
        bool has_launch = false;
        bool no_switch = false;
        bool has_profile = false;
        bool cli_exclusive = false;
        robopt::Profile cli_prof = robopt::Profile::Potato;
        std::string cli_res = "Auto";
        double cli_scale = 0.0;

        for (int i = 1; i < argc; ++i) {
            std::wstring a = winu::to_lower_w(argv[i]);
            if (a == L"/potato" || a == L"-potato") { has_profile = true; cli_prof = robopt::Profile::Potato; }
            else if (a == L"/fullquality" || a == L"-fullquality" || a == L"/quality" || a == L"-quality") { has_profile = true; cli_prof = robopt::Profile::FullQuality; }
            else if (a == L"/competitive" || a == L"-competitive") { has_profile = true; cli_prof = robopt::Profile::Competitive; }
            else if (a == L"/4x3" || a == L"-4x3" || a == L"/4:3" || a == L"-4:3" || a == L"/4x3-on" || a == L"-4x3-on") { has_4x3_on = true; }
            else if (a == L"/4x3-off" || a == L"-4x3-off" || a == L"/native" || a == L"-native") { has_4x3_off = true; }
            else if (a == L"/display-native" || a == L"-display-native") { has_display_native = true; }
            else if (a == L"/launch" || a == L"-launch" || a == L"/play" || a == L"-play") { has_launch = true; }
            else if (a == L"/no-switch" || a == L"-no-switch") { no_switch = true; }
            else if (a == L"/exclusive" || a == L"-exclusive") { cli_exclusive = true; }
            else if (a == L"/admin" || a == L"-admin") { has_admin = true; }
            else if (a == L"/restore" || a == L"-restore" || a == L"/revert" || a == L"-revert") { has_restore = true; }
            else if (a == L"/reset-network" || a == L"-reset-network" || a == L"/net-reset" || a == L"-net-reset") { has_net_reset = true; }
            else if (a.rfind(L"/res:", 0) == 0 || a.rfind(L"-res:", 0) == 0) {
                cli_res = winu::wide_to_utf8(std::wstring(argv[i]).substr(5));
            } else if (a.rfind(L"/scale:", 0) == 0 || a.rfind(L"-scale:", 0) == 0) {
                try {
                    double v = std::stod(winu::wide_to_utf8(std::wstring(argv[i]).substr(7)));
                    if (v >= 0.5 && v <= 1.0) cli_scale = v;
                } catch (...) { }
            }
        }

        if (has_display_native) {
            winu::restore_display_mode_native(cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (has_restore) {
            robopt::restore_all(backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (has_net_reset) {
            robopt::reset_network_defaults(backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (has_profile) {
            robopt::UserOptions opts;
            opts.profile = cli_prof;
            opts.stretch_4x3 = has_4x3_on;
            opts.switch_display_for_4x3 = !no_switch;
            opts.custom_resolution = has_4x3_on ? "4:3 (Auto)" : cli_res;
            opts.exclusive_fullscreen = cli_exclusive;
            opts.render_scale_override = cli_scale;
            robopt::apply_user_optimization(opts, backup_root, cli_log);
        } else if (has_4x3_on) {
            robopt::apply_4x3_stretched(backup_root, !no_switch, cli_log);
        } else if (has_4x3_off) {
            robopt::disable_4x3_stretched(backup_root, cli_log);
        }

        if (has_admin) {
            robopt::apply_admin_tweaks(backup_root, cli_log);
        }

        if (has_launch) {
            cli_log("[ROB-OPT] Launching ROB RUN via Steam...");
            ShellExecuteW(nullptr, L"open", L"steam://rungameid/4262460", nullptr, nullptr, SW_SHOWNORMAL);
            if (winu::is_display_stretched_4x3()) {
                bool seen = false;
                for (int i = 0; i < 60; ++i) {
                    Sleep(1000);
                    if (winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"start_protected_game.exe")) {
                        seen = true;
                        break;
                    }
                }
                if (seen) {
                    while (winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"start_protected_game.exe")) {
                        Sleep(2000);
                    }
                    winu::restore_display_mode_native(cli_log);
                }
            }
        }
        if (has_profile || has_4x3_on || has_4x3_off || has_admin || has_launch) {
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
    }
    if (argv) LocalFree(argv);

    int exit_code = ui::run_main_window(hInst, nCmdShow, backup_root);
    CoUninitialize();
    return exit_code;
}
