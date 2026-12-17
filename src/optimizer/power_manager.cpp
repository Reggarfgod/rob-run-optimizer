#include "optimizer/power_manager.hpp"

#include <objbase.h>
#include <powrprof.h>

namespace robopt {

namespace {

constexpr const char* kSubProcGuid = "54533251-82be-4824-96c1-47b60b740d00";
constexpr const char* kSubPcieGuid = "501a4d13-42af-4429-9fd1-a8218c268e20";
constexpr const char* kSubUsbGuid  = "2a737441-1930-4402-8d77-b2bebba308a3";

} // namespace

const std::vector<PowerSettingSpec>& get_tuned_power_specs() {
    static const std::vector<PowerSettingSpec> specs = {
        // Core CPU performance & parking
        {"PrevAcMinProc",     kSubProcGuid, "893dee8e-2bef-41e0-89c6-b55d0929964c", 100}, // PROCTHROTTLEMIN
        {"PrevAcMaxProc",     kSubProcGuid, "bc5038f7-23e0-4960-96da-33abaf5935ec", 100}, // PROCTHROTTLEMAX (fixed GUID)
        {"PrevAcMinCores",    kSubProcGuid, "0cc5b647-c1df-4637-891a-dec35c318583", 100}, // CPMINCORES
        {"PrevAcMaxCores",    kSubProcGuid, "ea062031-0e34-4ff1-9b6d-eb1059334028", 100}, // CPMAXCORES
        {"PrevAcBoostMode",   kSubProcGuid, "be337238-0d82-4146-a960-4f3749d470c7", 2},   // PERFBOOSTMODE (Aggressive)
        {"PrevAcBoostPol",    kSubProcGuid, "45bcc044-d885-43e2-8605-ee0ec6e96b59", 100}, // PERFBOOSTPOL (100%)
        {"PrevAcEpp",         kSubProcGuid, "36687f9e-e3a5-4dbf-b1dc-15eb381c6863", 0},   // PERFEPP (0 = max perf)
        {"PrevAcEpp1",        kSubProcGuid, "36687f9e-e3a5-4dbf-b1dc-15eb381c6864", 0},   // PERFEPP1 (class 1 = max perf)
        {"PrevAcLatUnpark",   kSubProcGuid, "616cdaa5-695e-4545-97ad-97dc2d1bdd88", 100}, // LATENCYHINTUNPARK
        {"PrevAcLatPerf",     kSubProcGuid, "619b7505-003b-4e82-b7a6-4dd29c300971", 100}, // LATENCYHINTPERF
        {"PrevAcThrottling",  kSubProcGuid, "3b04d4fd-1cc7-4f23-ab1c-d1337819c4bb", 0},   // THROTTLING (Off)
        {"PrevAcSchedPol",    kSubProcGuid, "93b8b6dc-0698-4d1c-9ee4-0644e900c85d", 2},   // SCHEDPOLICY (Prefer performant)
        {"PrevAcShortSched",  kSubProcGuid, "bae08b81-2d5e-4688-ad6a-13243356654b", 2},   // SHORTSCHEDPOLICY (Prefer performant)
        // PCIe & USB latency
        {"PrevAcPcieAspm",    kSubPcieGuid, "ee12f906-d277-404b-b6da-e5fa1a576df5", 0},   // ASPM Off
        {"PrevAcUsbSuspend",  kSubUsbGuid,  "48e6b7a6-50f5-4782-a5d4-53bb8f07e226", 0},   // USB Selective Suspend Off
    };
    return specs;
}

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

    int tuned = 0;
    for (const auto& spec : get_tuned_power_specs()) {
        GUID sub{}, set{};
        if (str_to_guid(spec.sub_guid, sub) && str_to_guid(spec.set_guid, set)) {
            if (PowerWriteACValueIndex(nullptr, pActive, &sub, &set, spec.target_ac_val) == ERROR_SUCCESS) {
                ++tuned;
            }
        }
    }
    if (tuned > 0) {
        PowerSetActiveScheme(nullptr, pActive);
        log("[ROB-OPT] OK: Unparked 100% CPU cores, enabled aggressive boost (EPP=0, P-core preference), disabled PCIe ASPM & USB suspend.");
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
                            const std::vector<std::pair<std::string, DWORD>>& saved_ac_vals,
                            const LogFn& log) {
    GUID g{};
    if (!str_to_guid(prev_plan_guid, g)) return;

    PowerSetActiveScheme(nullptr, &g);
    log("[ROB-OPT] OK: Restored power plan (" + prev_plan_guid + ").");

    for (const auto& kv : saved_ac_vals) {
        for (const auto& spec : get_tuned_power_specs()) {
            if (kv.first == spec.backup_key) {
                GUID sub{}, set{};
                if (str_to_guid(spec.sub_guid, sub) && str_to_guid(spec.set_guid, set)) {
                    PowerWriteACValueIndex(nullptr, &g, &sub, &set, kv.second);
                }
                break;
            }
        }
    }
    PowerSetActiveScheme(nullptr, &g);
}

} // namespace robopt
