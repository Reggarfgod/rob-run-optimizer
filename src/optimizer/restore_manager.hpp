#pragma once

#include "optimizer/profiles.hpp"

#include <string>

namespace robopt {

std::string get_system_summary(const fs::path& backup_root);
void restore_admin_tweaks_direct(const fs::path& backup_root, const LogFn& log);
void restore_all(const fs::path& backup_root, const LogFn& log);

} // namespace robopt
