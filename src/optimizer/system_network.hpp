#pragma once

#include "optimizer/profiles.hpp"

#include <string>

namespace robopt {

void apply_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log);
void apply_admin_tweaks(const fs::path& backup_root, const LogFn& log);
bool run_elevated_worker(const std::wstring& mode_flag, const fs::path& backup_root, const LogFn& log);

} // namespace robopt
