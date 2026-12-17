#pragma once

#include "optimizer/profiles.hpp"

#include <string>
#include <utility>
#include <vector>

namespace robopt {

struct PowerSettingSpec {
    const char* backup_key;
    const char* sub_guid;
    const char* set_guid;
    DWORD target_ac_val;
};

const std::vector<PowerSettingSpec>& get_tuned_power_specs();

std::string guid_to_str(const GUID& g);
bool str_to_guid(const std::string& s, GUID& out);

std::string get_active_power_plan_guid();
bool read_power_ac_index(const GUID& scheme, const GUID& sub, const GUID& setting, DWORD& out);

void activate_high_perf_power_plan(const LogFn& log);
void tune_active_power_ac_subsettings(const LogFn& log);
void restore_power_settings(const std::string& prev_plan_guid,
                            const std::vector<std::pair<std::string, DWORD>>& saved_ac_vals,
                            const LogFn& log);

} // namespace robopt
