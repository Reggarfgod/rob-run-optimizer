#pragma once

#include "common/win_utils.hpp"

#include <string>

namespace robopt {

using LogFn = winu::LogFn;

enum class Profile {
    Potato,
    FullQuality,
    Competitive
};

struct UserOptions {
    Profile profile = Profile::Potato;
    std::string custom_resolution = "Auto";
    bool stretch_4x3 = false;
    bool exclusive_fullscreen = true;
    int vram_budget_override_mb = 0; // 0 = Auto (DXGI)
};

// HKCU Paths
inline constexpr const wchar_t* kUnityRegPath        = L"Software\\Kefir\\ROB RUN";
inline constexpr const wchar_t* kGpuPrefRegPath      = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
inline constexpr const wchar_t* kGameBarRegPath      = L"Software\\Microsoft\\GameBar";
inline constexpr const wchar_t* kGameDvrRegPath      = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR";
inline constexpr const wchar_t* kGameCfgStorePath    = L"System\\GameConfigStore";
inline constexpr const wchar_t* kBgAppsRegPath       = L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications";
inline constexpr const wchar_t* kAppCompatLayersPath = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";

// HKLM Paths
inline constexpr const wchar_t* kIfeoBasePath        = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\ROB RUN.exe";
inline constexpr const wchar_t* kIfeoPerfPath        = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\ROB RUN.exe\\PerfOptions";
inline constexpr const wchar_t* kPriorityCtrlPath    = L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl";
inline constexpr const wchar_t* kKernelSessPath      = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel";
inline constexpr const wchar_t* kGpuSchedPath        = L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers";
inline constexpr const wchar_t* kPowerThrotPath      = L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling";
inline constexpr const wchar_t* kPschedPolicyPath    = L"SOFTWARE\\Policies\\Microsoft\\Windows\\Psched";
inline constexpr const wchar_t* kMmcssPath           = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
inline constexpr const wchar_t* kGamesTaskPath       = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games";
inline constexpr const wchar_t* kTcpIfBasePath       = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces";
inline constexpr const wchar_t* kNetClassPath        = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";

} // namespace robopt
