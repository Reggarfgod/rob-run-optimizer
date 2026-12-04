#include "optimizer/system_network.hpp"

#include "common/json_mini.hpp"

#include <iphlpapi.h>
#include <setupapi.h>
#include <devguid.h>
#include <cfgmgr32.h>

namespace robopt {

namespace j = json_mini;

std::vector<std::wstring> get_active_physical_if_guids() {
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

std::vector<std::string> get_active_physical_nic_names() {
    std::vector<std::string> nic_names;
    ULONG sz = 16384;
    std::vector<BYTE> buf(sz);
    PIP_ADAPTER_ADDRESSES addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, addrs, &sz);
    }
    if (rc == NO_ERROR) {
        for (PIP_ADAPTER_ADDRESSES a = addrs; a; a = a->Next) {
            if (a->OperStatus == IfOperStatusUp &&
                (a->IfType == IF_TYPE_ETHERNET_CSMACD || a->IfType == IF_TYPE_IEEE80211) &&
                a->Description) {
                nic_names.push_back(winu::wide_to_utf8(a->Description));
            }
        }
    }
    return nic_names;
}

void restart_active_net_adapters_by_guid(const std::set<std::wstring>& target_guids) {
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
        snap.set("Win32PrioritySeparation", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("GlobalTimerResolutionRequests", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", d) ? j::Value::make_int(d) : j::Value::make_null());
        snap.set("PowerThrottlingOff", winu::reg_read_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", d) ? j::Value::make_int(d) : j::Value::make_null());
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

    // 3. MMCSS Games CPU/GPU Scheduling Priority (no network throttling edits)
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
    }
    log("[ROB-ADMIN] OK: Optimized MMCSS Games CPU/GPU scheduling priority.");

    // 4. Global All-Games Kernel Boost: Foreground priority (0x26), Win11 sub-ms timers & no CPU power throttling
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPriorityCtrlPath, L"Win32PrioritySeparation", 0x26);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kKernelSessPath, L"GlobalTimerResolutionRequests", 1);
    winu::reg_write_dword(HKEY_LOCAL_MACHINE, kPowerThrotPath, L"PowerThrottlingOff", 1);
    log("[ROB-ADMIN] OK: Enabled global foreground scheduler (0x26), sub-ms timer precision & disabled CPU power throttling (network/NIC left untouched).");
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
