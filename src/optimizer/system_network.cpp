#include "optimizer/system_network.hpp"

#include "common/json_mini.hpp"

#include <iphlpapi.h>
#include <setupapi.h>
#include <devguid.h>
#include <cfgmgr32.h>

#include <regex>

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
