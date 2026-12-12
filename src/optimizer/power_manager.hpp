#pragma once

#include "optimizer/profiles.hpp"

#include <string>

namespace robopt {

std::string guid_to_str(const GUID& g);
bool str_to_guid(const std::string& s, GUID& out);

std::string get_active_power_plan_guid();
bool read_power_ac_index(const GUID& scheme, const GUID& sub, const GUID& setting, DWORD& out);

void activate_high_perf_power_plan(const LogFn& log);
void tune_active_power_ac_subsettings(const LogFn& log);
void restore_power_settings(const std::string& prev_plan_guid,
                            bool has_min_proc, DWORD prev_min_proc,
                            bool has_max_proc, DWORD prev_max_proc,
                            bool has_pcie_aspm, DWORD prev_pcie_aspm,
                            bool has_usb_suspend, DWORD prev_usb_suspend,
                            bool has_min_cores, DWORD prev_min_cores,
                            bool has_boost_mode, DWORD prev_boost_mode,
                            bool has_epp, DWORD prev_epp,
                            const LogFn& log);

} // namespace robopt
