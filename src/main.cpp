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

    if (argc >= 3 && (std::wstring(argv[1]) == L"--worker-admin-apply" || std::wstring(argv[1]) == L"--worker-admin-restore")) {
        fs::path broot(argv[2]);
        fs::path log_file = broot / "backups" / "admin_worker.log";
        std::string collected;
        auto wlog = [&](const std::string& m) { collected += m + "\r\n"; };
        if (std::wstring(argv[1]) == L"--worker-admin-apply") {
            robopt::apply_admin_tweaks_direct(broot, wlog);
        } else {
            robopt::restore_admin_tweaks_direct(broot, wlog);
        }
        winu::write_file_bytes(log_file, collected);
        LocalFree(argv);
        CoUninitialize();
        return 0;
    }

    fs::path backup_root = winu::resolve_writable_backup_root();

    if (argc >= 2) {
        std::wstring arg1 = winu::to_lower_w(argv[1]);
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* fp = nullptr;
            freopen_s(&fp, "CONOUT$", "w", stdout);
        }
        auto cli_log = [](const std::string& m) {
            std::printf("%s\n", m.c_str());
            std::fflush(stdout);
            OutputDebugStringA((m + "\n").c_str());
        };
        if (arg1 == L"/potato" || arg1 == L"-potato") {
            robopt::apply_user_optimization(robopt::Profile::Potato, backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (arg1 == L"/fullquality" || arg1 == L"-fullquality" || arg1 == L"/quality" || arg1 == L"-quality") {
            robopt::apply_user_optimization(robopt::Profile::FullQuality, backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (arg1 == L"/competitive" || arg1 == L"-competitive") {
            robopt::apply_user_optimization(robopt::Profile::Competitive, backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (arg1 == L"/admin" || arg1 == L"-admin") {
            robopt::apply_admin_tweaks(backup_root, cli_log);
            LocalFree(argv);
            CoUninitialize();
            return 0;
        }
        if (arg1 == L"/restore" || arg1 == L"-restore" || arg1 == L"/revert") {
            robopt::restore_all(backup_root, cli_log);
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
