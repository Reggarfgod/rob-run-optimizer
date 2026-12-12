#pragma once

#include "optimizer/profiles.hpp"

#include <string>

namespace robopt {

int recommended_texture_budget_mb(Profile prof, int vram_mb);
void ensure_backup(const fs::path& src, const fs::path& backup_dir, const std::string& tag, const LogFn& log);
void clear_old_steam_launch_wrapper(const fs::path& steam_userdata, const fs::path& backup_dir, bool steam_running, const LogFn& log);

void apply_user_optimization(const UserOptions& opts, const fs::path& backup_root, const LogFn& log);
void apply_user_optimization(Profile prof, const fs::path& backup_root, const LogFn& log);
void apply_4x3_stretched(const fs::path& backup_root, bool switch_display, const LogFn& log);
void disable_4x3_stretched(const fs::path& backup_root, const LogFn& log);

} // namespace robopt
