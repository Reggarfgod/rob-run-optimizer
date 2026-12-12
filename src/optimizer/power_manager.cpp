#include "optimizer/power_manager.hpp"

#include <objbase.h>
#include <powrprof.h>

namespace robopt {

namespace {

constexpr const char* kSubProcGuid      = "54533251-82be-4824-96c1-47b60b740d00";
constexpr const char* kSetMinProcGuid   = "893dee8e-2bef-41e0-89c6-b55d0929964c";
constexpr const char* kSetMaxProcGuid   = "bc53a6e6-912d-4c8d-b2d1-25b214959c03";
constexpr const char* kSetMinCoresGuid  = "0cc5b647-c1df-4637-891a-dec35c318583";
constexpr const char* kSetBoostModeGuid = "be337238-0d82-4146-a960-4f3749d470c7";
constexpr const char* kSetEppGuid       = "36687f9e-e3a5-4dbf-b1dc-15eb381c6863";
constexpr const char* kSubPcieGuid      = "501a4d13-42af-4429-9fd1-a8218c268e20";
constexpr const char* kSetAspmGuid      = "ee12f906-d277-404b-b6da-e5fa1a576df5";
constexpr const char* kSubUsbGuid       = "2a737441-1930-4402-8d77-b2bebba308a3";
constexpr const char* kSetUsbSuspGuid   = "48e6b7a6-50f5-4782-a5d4-53bb8f07e226";

} // namespace

std::string guid_to_str(const GUID& g) {
    wchar_t buf[64]{};
    StringFromGUID2(g, buf, 64);
    std::string s = winu::wide_to_utf8(buf);
    if (s.size() >= 2 && s.front() == '{' && s.back() == '}') {
        s = s.substr(1, s.size() - 2);
    }
    return winu::to_lower(s);
}

bool str_to_guid(const std::string& s, GUID& out) {
    std::string wrapped = s;
    if (wrapped.empty()) return false;
    if (wrapped.front() != '{') wrapped = "{" + wrapped + "}";
    return SUCCEEDED(CLSIDFromString(winu::utf8_to_wide(wrapped).c_str(), &out));
}

std::string get_active_power_plan_guid() {
    GUID* pActive = nullptr;
    if (PowerGetActiveScheme(nullptr, &pActive) == ERROR_SUCCESS && pActive) {
        std::string res = guid_to_str(*pActive);
        LocalFree(pActive);
        return res;
    }
    return "";
}

bool read_power_ac_index(const GUID& scheme, const GUID& sub, const GUID& setting, DWORD& out) {
    return PowerReadACValueIndex(nullptr, &scheme, &sub, &setting, &out) == ERROR_SUCCESS;
}

void tune_active_power_ac_subsettings(const LogFn& log) {
    GUID* pActive = nullptr;
    if (PowerGetActiveScheme(nullptr, &pActive) != ERROR_SUCCESS || !pActive) return;

    GUID sub_proc{}, set_minproc{}, set_maxproc{}, set_mincores{}, set_boost{}, set_epp{};
    GUID sub_pcie{}, set_aspm{}, sub_usb{}, set_usbsus{};
    str_to_guid(kSubProcGuid, sub_proc);
    str_to_guid(kSetMinProcGuid, set_minproc);
    str_to_guid(kSetMaxProcGuid, set_maxproc);
    str_to_guid(kSetMinCoresGuid, set_mincores);
    str_to_guid(kSetBoostModeGuid, set_boost);
    str_to_guid(kSetEppGuid, set_epp);
    str_to_guid(kSubPcieGuid, sub_pcie);
    str_to_guid(kSetAspmGuid, set_aspm);
    str_to_guid(kSubUsbGuid, sub_usb);
    str_to_guid(kSetUsbSuspGuid, set_usbsus);

    int tuned = 0;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_minproc, 100) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_maxproc, 100) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_mincores, 100) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_boost, 2) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_proc, &set_epp, 0) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_pcie, &set_aspm, 0) == ERROR_SUCCESS) ++tuned;
    if (PowerWriteACValueIndex(nullptr, pActive, &sub_usb, &set_usbsus, 0) == ERROR_SUCCESS) ++tuned;
    if (tuned > 0) {
        PowerSetActiveScheme(nullptr, pActive);
        log("[ROB-OPT] OK: Unparked 100% CPU cores, enabled aggressive boost (EPP=0), disabled PCIe ASPM & USB suspend.");
    }
    LocalFree(pActive);
}

void activate_high_perf_power_plan(const LogFn& log) {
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

void restore_power_settings(const std::string& prev_plan_guid,
                            bool has_min_proc, DWORD prev_min_proc,
                            bool has_max_proc, DWORD prev_max_proc,
                            bool has_pcie_aspm, DWORD prev_pcie_aspm,
                            bool has_usb_suspend, DWORD prev_usb_suspend,
                            bool has_min_cores, DWORD prev_min_cores,
                            bool has_boost_mode, DWORD prev_boost_mode,
                            bool has_epp, DWORD prev_epp,
                            const LogFn& log) {
    GUID g{};
    if (!str_to_guid(prev_plan_guid, g)) return;

    PowerSetActiveScheme(nullptr, &g);
    log("[ROB-OPT] OK: Restored power plan (" + prev_plan_guid + ").");

    GUID sub_proc{}, set_minproc{}, set_maxproc{}, set_mincores{}, set_boost{}, set_epp{};
    GUID sub_pcie{}, set_aspm{}, sub_usb{}, set_usbsus{};
    str_to_guid(kSubProcGuid, sub_proc);
    str_to_guid(kSetMinProcGuid, set_minproc);
    str_to_guid(kSetMaxProcGuid, set_maxproc);
    str_to_guid(kSetMinCoresGuid, set_mincores);
    str_to_guid(kSetBoostModeGuid, set_boost);
    str_to_guid(kSetEppGuid, set_epp);
    str_to_guid(kSubPcieGuid, sub_pcie);
    str_to_guid(kSetAspmGuid, set_aspm);
    str_to_guid(kSubUsbGuid, sub_usb);
    str_to_guid(kSetUsbSuspGuid, set_usbsus);

    if (has_min_proc)    PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_minproc, prev_min_proc);
    if (has_max_proc)    PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_maxproc, prev_max_proc);
    if (has_min_cores)   PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_mincores, prev_min_cores);
    if (has_boost_mode)  PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_boost, prev_boost_mode);
    if (has_epp)         PowerWriteACValueIndex(nullptr, &g, &sub_proc, &set_epp, prev_epp);
    if (has_pcie_aspm)   PowerWriteACValueIndex(nullptr, &g, &sub_pcie, &set_aspm, prev_pcie_aspm);
    if (has_usb_suspend) PowerWriteACValueIndex(nullptr, &g, &sub_usb, &set_usbsus, prev_usb_suspend);
    PowerSetActiveScheme(nullptr, &g);
}

} // namespace robopt
