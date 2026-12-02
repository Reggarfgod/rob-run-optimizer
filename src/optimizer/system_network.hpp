#pragma once

#include "optimizer/profiles.hpp"

#include <set>
#include <string>
#include <vector>

namespace robopt {

std::vector<std::wstring> get_active_physical_if_guids();
std::vector<std::string> get_active_physical_nic_names();
void restart_active_net_adapters_by_guid(const std::set<std::wstring>& target_guids);

void apply_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log);
void apply_admin_tweaks(const fs::path& backup_root, const LogFn& log);
bool run_elevated_worker(const std::wstring& mode_flag, const fs::path& backup_root, const LogFn& log);

} // namespace robopt
