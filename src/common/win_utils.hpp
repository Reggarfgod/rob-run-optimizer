#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace winu {

using LogFn = std::function<void(const std::string&)>;

// String & Text Helpers
std::wstring utf8_to_wide(const std::string& s);
std::string wide_to_utf8(const std::wstring& w);
std::string to_lower(std::string s);
std::wstring to_lower_w(std::wstring s);
std::vector<std::string> split_lines_preserve(const std::string& data, bool& used_crlf);

// File I/O Helpers
bool read_file_bytes(const fs::path& p, std::string& out);
bool write_file_bytes(const fs::path& p, const std::string& data);

// Registry Helpers
bool reg_key_exists(HKEY root, const std::wstring& subkey);
bool reg_read_string(HKEY root, const std::wstring& subkey, const std::wstring& name, std::wstring& out);
bool reg_read_dword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD& out);
bool reg_read_qword(HKEY root, const std::wstring& subkey, const std::wstring& name, uint64_t& out);
bool reg_write_string(HKEY root, const std::wstring& subkey, const std::wstring& name, const std::wstring& val);
bool reg_write_dword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD val);
void reg_delete_value(HKEY root, const std::wstring& subkey, const std::wstring& name);
void reg_delete_tree(HKEY root, const std::wstring& subkey);

// Process & Privilege Helpers
bool is_process_running(const std::wstring& exe_name_lower);
std::vector<DWORD> get_pids_by_name(const std::wstring& exe_name_lower);
bool is_elevated();
std::wstring get_self_exe_path();
bool close_game_and_steam(const LogFn& log);

// System Paths, Steam & Hardware Detection
fs::path resolve_writable_backup_root();
fs::path get_local_low_path();
fs::path get_steam_install_path();
std::vector<fs::path> get_steam_library_paths(const fs::path& steam_root);
fs::path find_rob_run_game_dir(const std::vector<fs::path>& libs);
void get_native_resolution(int& w, int& h, int* hz = nullptr);
void get_monitor_native_resolution(int& w, int& h, int* hz = nullptr);
bool get_mode_max_hz(int w, int h, int& out_hz);
void compute_auto_4x3_resolution(int& out_w, int& out_h, int* out_hz = nullptr, bool* exact_supported = nullptr);
bool is_display_stretched_4x3();
bool switch_display_mode_stretched(int w, int h, int hz, const LogFn& log = nullptr);
bool restore_display_mode_native(const LogFn& log = nullptr);
bool set_display_stretched_scaling(std::vector<int>* prev_scalings = nullptr, const LogFn& log = nullptr);
bool restore_display_scaling(const std::vector<int>& prev_scalings, const LogFn& log = nullptr);
void get_gpu_info(std::string& gpu_name, int& vram_mb);
int get_gpu_vram_mb();

// Hidden Command Execution
std::string run_hidden_command_capture(const std::wstring& cmd_line);
int run_hidden_command(const std::wstring& cmd_line);

} // namespace winu
