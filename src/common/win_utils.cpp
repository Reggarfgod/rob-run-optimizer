#include "common/win_utils.hpp"

#include <tlhelp32.h>
#include <dxgi.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cwctype>
#include <fstream>
#include <regex>
#include <sstream>

namespace winu {

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::wstring to_lower_w(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towlower(c));
    });
    return s;
}

std::vector<std::string> split_lines_preserve(const std::string& data, bool& used_crlf) {
    used_crlf = (data.find("\r\n") != std::string::npos);
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < data.size(); ++i) {
        if (data[i] == '\r') {
            if (i + 1 < data.size() && data[i + 1] == '\n') ++i;
            lines.push_back(cur);
            cur.clear();
        } else if (data[i] == '\n') {
            lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(data[i]);
        }
    }
    if (!cur.empty() || (!data.empty() && data.back() != '\n' && data.back() != '\r')) {
        lines.push_back(cur);
    }
    return lines;
}

bool read_file_bytes(const fs::path& p, std::string& out) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool write_file_bytes(const fs::path& p, const std::string& data) {
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

// --- Registry Helpers ---

bool reg_key_exists(HKEY root, const std::wstring& subkey) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS) {
        RegCloseKey(h);
        return true;
    }
    return false;
}

bool reg_read_string(HKEY root, const std::wstring& subkey, const std::wstring& name, std::wstring& out) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    LONG rc = RegQueryValueExW(h, name.c_str(), nullptr, &type, nullptr, &cb);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || cb == 0) {
        RegCloseKey(h);
        return false;
    }
    std::wstring buf(cb / sizeof(wchar_t), L'\0');
    rc = RegQueryValueExW(h, name.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(&buf[0]), &cb);
    RegCloseKey(h);
    if (rc != ERROR_SUCCESS) return false;
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    out = buf;
    return true;
}

bool reg_read_dword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD& out) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    DWORD type = 0, val = 0, cb = sizeof(val);
    LONG rc = RegQueryValueExW(h, name.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(&val), &cb);
    RegCloseKey(h);
    if (rc != ERROR_SUCCESS || type != REG_DWORD) return false;
    out = val;
    return true;
}

bool reg_read_qword(HKEY root, const std::wstring& subkey, const std::wstring& name, uint64_t& out) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = sizeof(uint64_t);
    uint64_t val = 0;
    LONG rc = RegQueryValueExW(h, name.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(&val), &cb);
    RegCloseKey(h);
    if (rc == ERROR_SUCCESS && (type == REG_QWORD || type == REG_BINARY) && cb >= sizeof(uint64_t)) {
        out = val;
        return true;
    }
    if (rc == ERROR_SUCCESS && type == REG_DWORD && cb >= sizeof(DWORD)) {
        out = static_cast<uint32_t>(val);
        return true;
    }
    return false;
}

bool reg_write_string(HKEY root, const std::wstring& subkey, const std::wstring& name, const std::wstring& val) {
    HKEY h = nullptr;
    if (RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr) != ERROR_SUCCESS)
        return false;
    DWORD cb = static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t));
    LONG rc = RegSetValueExW(h, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()), cb);
    RegCloseKey(h);
    return rc == ERROR_SUCCESS;
}

bool reg_write_dword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD val) {
    HKEY h = nullptr;
    if (RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr) != ERROR_SUCCESS)
        return false;
    LONG rc = RegSetValueExW(h, name.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
    RegCloseKey(h);
    return rc == ERROR_SUCCESS;
}

void reg_delete_value(HKEY root, const std::wstring& subkey, const std::wstring& name) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_SET_VALUE, &h) == ERROR_SUCCESS) {
        RegDeleteValueW(h, name.c_str());
        RegCloseKey(h);
    }
}

void reg_delete_tree(HKEY root, const std::wstring& subkey) {
    RegDeleteTreeW(root, subkey.c_str());
}

// --- Process & Privilege Helpers ---

bool is_process_running(const std::wstring& exe_name_lower) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (to_lower_w(pe.szExeFile) == exe_name_lower) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

std::vector<DWORD> get_pids_by_name(const std::wstring& exe_name_lower) {
    std::vector<DWORD> pids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return pids;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (to_lower_w(pe.szExeFile) == exe_name_lower) {
                pids.push_back(pe.th32ProcessID);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pids;
}

bool is_elevated() {
    BOOL admin = FALSE;
    PSID sid = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(nullptr, sid, &admin);
        FreeSid(sid);
    }
    return admin == TRUE;
}

std::wstring get_self_exe_path() {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return std::wstring(buf, n);
}

bool close_game_and_steam(const LogFn& log) {
    log("[UI] Closing ROB RUN and exiting Steam...");
    for (const wchar_t* proc_name : {L"rob run.exe", L"start_protected_game.exe"}) {
        for (DWORD pid : get_pids_by_name(proc_name)) {
            EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
                DWORD wpid = 0;
                GetWindowThreadProcessId(hwnd, &wpid);
                if (wpid == static_cast<DWORD>(lp)) {
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return TRUE;
            }, static_cast<LPARAM>(pid));
            HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
            if (h) {
                if (WaitForSingleObject(h, 3000) != WAIT_OBJECT_0) TerminateProcess(h, 0);
                CloseHandle(h);
            }
        }
    }

    if (is_process_running(L"steam.exe")) {
        fs::path steam_root = get_steam_install_path();
        fs::path steam_exe;
        if (!steam_root.empty()) {
            steam_exe = steam_root / "steam.exe";
        } else {
            wchar_t pf86[MAX_PATH]{};
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILESX86, nullptr, 0, pf86))) {
                steam_exe = fs::path(pf86) / "Steam" / "steam.exe";
            }
        }
        std::error_code ec;
        if (!steam_exe.empty() && fs::exists(steam_exe, ec)) {
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            std::wstring cmd = L"\"" + steam_exe.wstring() + L"\" -shutdown";
            if (CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
        }
        for (int i = 0; i < 15 && is_process_running(L"steam.exe"); ++i) {
            Sleep(250);
        }
        for (DWORD pid : get_pids_by_name(L"steam.exe")) {
            HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
            if (h) { TerminateProcess(h, 0); CloseHandle(h); }
        }
    }
    log("[UI] ROB RUN and Steam closed.");
    return true;
}

// --- System Paths, Steam & Hardware Detection ---

fs::path resolve_writable_backup_root() {
    fs::path exe_dir = fs::path(get_self_exe_path()).parent_path();
    std::error_code ec;
    // 1. If a local portable backups/ folder already exists beside the exe, preserve & use it.
    fs::path local_bak = exe_dir / "backups";
    if (fs::exists(local_bak, ec) && fs::is_directory(local_bak, ec)) {
        fs::path probe = local_bak / ".write_probe";
        std::ofstream ofs(probe, std::ios::binary);
        if (ofs.good()) {
            ofs.close();
            fs::remove(probe, ec);
            return exe_dir;
        }
    }
    // 2. For global/public distribution (Downloads, Desktop, Program Files), store backups cleanly in %LOCALAPPDATA%.
    wchar_t local_app[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local_app))) {
        fs::path legacy_app = fs::path(local_app) / "RobRunOptimizer";
        if (fs::exists(legacy_app / "backups", ec)) return legacy_app;
        fs::path app_root = fs::path(local_app) / "RobOpt";
        fs::create_directories(app_root / "backups", ec);
        if (!ec) return app_root;
    }
    // 3. Final fallback next to exe.
    fs::create_directories(local_bak, ec);
    return exe_dir;
}

fs::path get_local_low_path() {
    static const GUID local_low_id = {0xA520A1A4, 0x1780, 0x4FF6, {0xBD, 0x18, 0x16, 0x73, 0x43, 0xC5, 0xAF, 0x16}};
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(local_low_id, 0, nullptr, &p)) && p) {
        fs::path res(p);
        CoTaskMemFree(p);
        if (fs::exists(res)) return res;
    }
    wchar_t local_app[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local_app))) {
        return fs::path(local_app).parent_path() / "LocalLow";
    }
    wchar_t prof[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, prof))) {
        return fs::path(prof) / "AppData" / "LocalLow";
    }
    return fs::path("C:\\Users\\Default\\AppData\\LocalLow");
}

fs::path get_steam_install_path() {
    std::vector<fs::path> candidates;
    std::wstring s;
    if (reg_read_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", s)) {
        std::replace(s.begin(), s.end(), L'/', L'\\');
        candidates.emplace_back(s);
    }
    if (reg_read_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"SteamClientDll", s) && !s.empty()) {
        candidates.emplace_back(fs::path(s).parent_path());
    }
    if (reg_read_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath", s)) {
        candidates.emplace_back(s);
    }
    if (reg_read_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath", s)) {
        candidates.emplace_back(s);
    }
    wchar_t pf86[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILESX86, nullptr, 0, pf86))) {
        candidates.emplace_back(fs::path(pf86) / "Steam");
    }
    wchar_t pf[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
        candidates.emplace_back(fs::path(pf) / "Steam");
    }
    for (const auto& c : candidates) {
        std::error_code ec;
        if (!c.empty() && fs::exists(c, ec)) return c;
    }
    return {};
}

std::vector<fs::path> get_steam_library_paths(const fs::path& steam_root) {
    std::vector<fs::path> libs;
    std::error_code ec;
    if (steam_root.empty() || !fs::exists(steam_root, ec)) return libs;
    libs.push_back(steam_root);
    fs::path vdf = steam_root / "steamapps" / "libraryfolders.vdf";
    std::string content;
    if (read_file_bytes(vdf, content)) {
        std::regex re(R"rx(^\s*"path"\s+"([^"]+)")rx");
        bool crlf = false;
        for (const auto& line : split_lines_preserve(content, crlf)) {
            std::smatch m;
            if (std::regex_search(line, m, re)) {
                std::string raw = m[1].str();
                std::string clean;
                for (size_t i = 0; i < raw.size(); ++i) {
                    if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == '\\') {
                        clean.push_back('\\');
                        ++i;
                    } else {
                        clean.push_back(raw[i]);
                    }
                }
                fs::path lp = utf8_to_wide(clean);
                if (fs::exists(lp, ec)) {
                    bool dup = false;
                    for (const auto& existing : libs) {
                        if (to_lower_w(existing.wstring()) == to_lower_w(lp.wstring())) { dup = true; break; }
                    }
                    if (!dup) libs.push_back(lp);
                }
            }
        }
    }
    return libs;
}

fs::path find_rob_run_game_dir(const std::vector<fs::path>& libs) {
    std::error_code ec;
    for (const auto& lib : libs) {
        fs::path acf = lib / "steamapps" / "appmanifest_4262460.acf";
        std::string content;
        if (read_file_bytes(acf, content)) {
            std::regex re(R"rx(^\s*"installdir"\s+"([^"]+)")rx");
            bool crlf = false;
            for (const auto& line : split_lines_preserve(content, crlf)) {
                std::smatch m;
                if (std::regex_search(line, m, re)) {
                    fs::path cand = lib / "steamapps" / "common" / utf8_to_wide(m[1].str());
                    if (fs::exists(cand / "ROB RUN.exe", ec)) return cand;
                }
            }
        }
        fs::path fb = lib / "steamapps" / "common" / "Rob Run";
        if (fs::exists(fb / "ROB RUN.exe", ec)) return fb;
        fs::path fb2 = lib / "steamapps" / "common" / "ROB RUN";
        if (fs::exists(fb2 / "ROB RUN.exe", ec)) return fb2;
    }
    return {};
}

void get_native_resolution(int& w, int& h, int* hz) {
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmPelsWidth > 0 && dm.dmPelsHeight > 0) {
        w = static_cast<int>(dm.dmPelsWidth);
        h = static_cast<int>(dm.dmPelsHeight);
        if (hz) *hz = static_cast<int>(dm.dmDisplayFrequency);
        return;
    }
    w = GetSystemMetrics(SM_CXSCREEN);
    h = GetSystemMetrics(SM_CYSCREEN);
    if (w <= 0 || h <= 0) { w = 1920; h = 1080; }
    if (hz) *hz = 60;
}

void get_monitor_native_resolution(int& w, int& h, int* hz) {
    // 1. Try hardware target active mode from Windows CCD API (reflects true panel resolution even when desktop is 4:3)
    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) == ERROR_SUCCESS && np > 0 && nm > 0) {
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, paths.data(), &nm, modes.data(), nullptr) == ERROR_SUCCESS) {
            for (UINT32 i = 0; i < np; ++i) {
                UINT32 ti = paths[i].targetInfo.modeInfoIdx;
                if (ti < nm && modes[ti].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
                    const auto& sig = modes[ti].targetMode.targetVideoSignalInfo;
                    if (sig.activeSize.cx > 0 && sig.activeSize.cy > 0) {
                        w = static_cast<int>(sig.activeSize.cx);
                        h = static_cast<int>(sig.activeSize.cy);
                        if (hz) {
                            if (sig.vSyncFreq.Denominator > 0) {
                                *hz = static_cast<int>((sig.vSyncFreq.Numerator + sig.vSyncFreq.Denominator / 2) / sig.vSyncFreq.Denominator);
                            } else {
                                *hz = 60;
                            }
                        }
                        return;
                    }
                }
            }
        }
    }

    // 2. Fallback: scan EnumDisplaySettingsW for max resolution in current orientation
    int cur_w = 1920, cur_h = 1080, cur_hz = 60;
    get_native_resolution(cur_w, cur_h, &cur_hz);
    bool cur_landscape = (cur_w >= cur_h);

    long long best_area = 0;
    int best_w = cur_w, best_h = cur_h, best_hz = cur_hz;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &dm); ++i) {
        if (dm.dmBitsPerPel != 32 || dm.dmPelsWidth == 0 || dm.dmPelsHeight == 0) continue;
        bool mode_landscape = (dm.dmPelsWidth >= dm.dmPelsHeight);
        if (mode_landscape != cur_landscape) continue;
        long long area = static_cast<long long>(dm.dmPelsWidth) * static_cast<long long>(dm.dmPelsHeight);
        int f = static_cast<int>(dm.dmDisplayFrequency);
        if (area > best_area || (area == best_area && f > best_hz)) {
            best_area = area;
            best_w = static_cast<int>(dm.dmPelsWidth);
            best_h = static_cast<int>(dm.dmPelsHeight);
            best_hz = f;
        }
    }
    w = best_w;
    h = best_h;
    if (hz) *hz = best_hz;
}

bool get_mode_max_hz(int w, int h, int& out_hz) {
    int best = 0;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &dm); ++i) {
        if (dm.dmBitsPerPel == 32 &&
            static_cast<int>(dm.dmPelsWidth) == w &&
            static_cast<int>(dm.dmPelsHeight) == h) {
            int f = static_cast<int>(dm.dmDisplayFrequency);
            if (f > best) best = f;
        }
    }
    if (best > 0) {
        out_hz = best;
        return true;
    }
    return false;
}

void compute_auto_4x3_resolution(int& out_w, int& out_h, int* out_hz, bool* exact_supported) {
    int nat_w = 1920, nat_h = 1080, nat_hz = 60;
    get_monitor_native_resolution(nat_w, nat_h, &nat_hz);

    int ideal_w = ((nat_h * 4 + 1) / 3);
    ideal_w = (ideal_w + 1) & ~1; // align to even width (1080->1440, 1440->1920, 2160->2880, 900->1200, 768->1024, 720->960)
    int ideal_h = nat_h;

    int exact_hz = 0;
    if (get_mode_max_hz(ideal_w, ideal_h, exact_hz)) {
        out_w = ideal_w;
        out_h = ideal_h;
        if (out_hz) *out_hz = exact_hz;
        if (exact_supported) *exact_supported = true;
        return;
    }

    // Fallback: pick highest supported 4:3 mode exposed by the display driver (e.g. 1280x960 / 1024x768)
    long long best_area = 0;
    int best_w = 0, best_h = 0, best_hz = 0;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &dm); ++i) {
        if (dm.dmBitsPerPel != 32) continue;
        int mw = static_cast<int>(dm.dmPelsWidth);
        int mh = static_cast<int>(dm.dmPelsHeight);
        if (mw < 640 || mh < 480 || mw > nat_w || mh > nat_h) continue;
        if (std::abs(mw * 3 - mh * 4) <= 16) {
            long long area = static_cast<long long>(mw) * static_cast<long long>(mh);
            int f = static_cast<int>(dm.dmDisplayFrequency);
            if (area > best_area || (area == best_area && f > best_hz)) {
                best_area = area;
                best_w = mw;
                best_h = mh;
                best_hz = f;
            }
        }
    }

    if (best_w > 0 && best_h > 0) {
        out_w = best_w;
        out_h = best_h;
        if (out_hz) *out_hz = best_hz;
        if (exact_supported) *exact_supported = false;
        return;
    }

    out_w = ideal_w;
    out_h = ideal_h;
    if (out_hz) *out_hz = nat_hz;
    if (exact_supported) *exact_supported = false;
}

bool is_display_stretched_4x3() {
    int cur_w = 0, cur_h = 0, nat_w = 0, nat_h = 0;
    get_native_resolution(cur_w, cur_h);
    get_monitor_native_resolution(nat_w, nat_h);
    return cur_w > 0 && nat_w > 0 && (cur_w != nat_w || cur_h != nat_h);
}

bool switch_display_mode_stretched(int w, int h, int hz, const LogFn& log) {
    DEVMODEW best{};
    bool found_stretch = false;
    bool found_any = false;
    int best_hz = -1;

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &dm); ++i) {
        if (dm.dmBitsPerPel != 32) continue;
        if (static_cast<int>(dm.dmPelsWidth) != w || static_cast<int>(dm.dmPelsHeight) != h) continue;
        int f = static_cast<int>(dm.dmDisplayFrequency);
        bool is_stretch = (dm.dmDisplayFixedOutput == DMDFO_STRETCH);
        bool match_target_hz = (hz > 0 && f == hz);
        bool best_match_hz = (hz > 0 && best_hz == hz);

        if (!found_any) {
            best = dm;
            best_hz = f;
            found_any = true;
            found_stretch = is_stretch;
        } else if ((is_stretch && !found_stretch) ||
                   (is_stretch == found_stretch && ((match_target_hz && !best_match_hz) || (match_target_hz == best_match_hz && f > best_hz)))) {
            best = dm;
            best_hz = f;
            found_stretch = is_stretch;
        }
    }

    if (!found_any) {
        ZeroMemory(&best, sizeof(best));
        best.dmSize = sizeof(best);
        EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &best);
        best.dmPelsWidth = static_cast<DWORD>(w);
        best.dmPelsHeight = static_cast<DWORD>(h);
        if (hz > 0) best.dmDisplayFrequency = static_cast<DWORD>(hz);
    }

    best.dmDisplayFixedOutput = DMDFO_STRETCH;
    best.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFIXEDOUTPUT;
    if (best.dmDisplayFrequency > 0) best.dmFields |= DM_DISPLAYFREQUENCY;

    LONG rc = ChangeDisplaySettingsExW(nullptr, &best, nullptr, 0, nullptr);
    if (rc != DISP_CHANGE_SUCCESSFUL) {
        // Retry without forcing DM_DISPLAYFREQUENCY in case monitor rejects exact Hz
        best.dmFields &= ~DM_DISPLAYFREQUENCY;
        rc = ChangeDisplaySettingsExW(nullptr, &best, nullptr, 0, nullptr);
    }
    if (rc != DISP_CHANGE_SUCCESSFUL) {
        if (log) log("[ROB-OPT] WARNING: ChangeDisplaySettingsExW(" + std::to_string(w) + "x" + std::to_string(h) + ") returned " + std::to_string(rc));
        return false;
    }

    // Verify active Windows CCD path is Stretched (3); force if driver defaulted to Aspect Ratio (4) or Centered (2)
    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) == ERROR_SUCCESS && np > 0 && nm > 0) {
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, paths.data(), &nm, modes.data(), nullptr) == ERROR_SUCCESS) {
            bool need_sdc = false;
            for (UINT32 i = 0; i < np; ++i) {
                if (paths[i].targetInfo.scaling != DISPLAYCONFIG_SCALING_STRETCHED) {
                    paths[i].targetInfo.scaling = DISPLAYCONFIG_SCALING_STRETCHED;
                    need_sdc = true;
                }
            }
            if (need_sdc) {
                SetDisplayConfig(np, paths.data(), nm, modes.data(),
                                 SDC_APPLY | SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_ALLOW_CHANGES);
            }
        }
    }

    if (log) {
        log("[ROB-OPT] OK: Active display switched to " + std::to_string(w) + "x" + std::to_string(h) +
            " @ " + std::to_string(best.dmDisplayFrequency) + "Hz Stretched (DMDFO_STRETCH, no black bars).");
    }
    return true;
}

bool restore_display_mode_native(const LogFn& log) {
    LONG rc = ChangeDisplaySettingsExW(nullptr, nullptr, nullptr, 0, nullptr);
    if (rc == DISP_CHANGE_SUCCESSFUL) {
        int cur_w = 0, cur_h = 0, cur_hz = 0;
        get_native_resolution(cur_w, cur_h, &cur_hz);
        if (log) {
            log("[ROB-OPT] OK: Restored native display mode (" + std::to_string(cur_w) + "x" +
                std::to_string(cur_h) + " @ " + std::to_string(cur_hz) + "Hz).");
        }
        return true;
    }
    return false;
}

bool set_display_stretched_scaling(std::vector<int>* prev_scalings, const LogFn& log) {
    UINT32 np = 0, nm = 0;
    DISPLAYCONFIG_TOPOLOGY_ID topo = DISPLAYCONFIG_TOPOLOGY_INTERNAL;
    if (GetDisplayConfigBufferSizes(QDC_DATABASE_CURRENT, &np, &nm) != ERROR_SUCCESS || np == 0) {
        return false;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
    if (QueryDisplayConfig(QDC_DATABASE_CURRENT, &np, paths.data(), &nm, modes.data(), &topo) != ERROR_SUCCESS) {
        return false;
    }

    if (prev_scalings) prev_scalings->clear();
    bool need_apply = false;
    for (UINT32 i = 0; i < np; ++i) {
        if (prev_scalings) prev_scalings->push_back(static_cast<int>(paths[i].targetInfo.scaling));
        if (paths[i].targetInfo.scaling != DISPLAYCONFIG_SCALING_STRETCHED) {
            paths[i].targetInfo.scaling = DISPLAYCONFIG_SCALING_STRETCHED;
            need_apply = true;
        }
    }

    if (!need_apply) {
        if (log) log("[ROB-OPT] OK: Windows display scaling is already Stretched (no black bars).");
        return true;
    }

    LONG rc = SetDisplayConfig(np, paths.data(), nm, modes.data(),
                               SDC_APPLY | SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_ALLOW_CHANGES | SDC_SAVE_TO_DATABASE);
    if (rc == ERROR_SUCCESS) {
        if (log) log("[ROB-OPT] OK: Set Windows display scaling to Stretched (full-screen, no black bars).");
        return true;
    }
    if (log) log("[ROB-OPT] INFO: Windows CCD SetDisplayConfig returned " + std::to_string(rc) + "; if black bars appear, set GPU Scaling -> Full-screen in NVIDIA/AMD Control Panel.");
    return false;
}

bool restore_display_scaling(const std::vector<int>& prev_scalings, const LogFn& log) {
    if (prev_scalings.empty()) return true;
    UINT32 np = 0, nm = 0;
    DISPLAYCONFIG_TOPOLOGY_ID topo = DISPLAYCONFIG_TOPOLOGY_INTERNAL;
    if (GetDisplayConfigBufferSizes(QDC_DATABASE_CURRENT, &np, &nm) != ERROR_SUCCESS || np == 0) {
        return false;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
    if (QueryDisplayConfig(QDC_DATABASE_CURRENT, &np, paths.data(), &nm, modes.data(), &topo) != ERROR_SUCCESS) {
        return false;
    }

    bool changed = false;
    for (UINT32 i = 0; i < np && i < prev_scalings.size(); ++i) {
        auto orig = static_cast<DISPLAYCONFIG_SCALING>(prev_scalings[i]);
        if (paths[i].targetInfo.scaling != orig) {
            paths[i].targetInfo.scaling = orig;
            changed = true;
        }
    }
    if (!changed) return true;

    LONG rc = SetDisplayConfig(np, paths.data(), nm, modes.data(),
                               SDC_APPLY | SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_ALLOW_CHANGES | SDC_SAVE_TO_DATABASE);
    if (rc == ERROR_SUCCESS && log) {
        log("[ROB-OPT] OK: Restored original Windows display scaling mode.");
    }
    return rc == ERROR_SUCCESS;
}

void get_gpu_info(std::string& gpu_name, int& vram_mb) {
    gpu_name = "Unknown GPU";
    uint64_t max_bytes = 0;

    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory) {
        IDXGIAdapter1* adapter = nullptr;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
                    if (desc.DedicatedVideoMemory > max_bytes) {
                        max_bytes = static_cast<uint64_t>(desc.DedicatedVideoMemory);
                        gpu_name = wide_to_utf8(desc.Description);
                    }
                }
            }
            adapter->Release();
        }
        factory->Release();
    }

    if (max_bytes == 0) {
        HKEY hClass = nullptr;
        const wchar_t* cls = L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, cls, 0, KEY_READ, &hClass) == ERROR_SUCCESS) {
            wchar_t sub[256];
            for (DWORD i = 0;; ++i) {
                DWORD len = static_cast<DWORD>(std::size(sub));
                if (RegEnumKeyExW(hClass, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
                uint64_t qw = 0;
                if (reg_read_qword(HKEY_LOCAL_MACHINE, std::wstring(cls) + L"\\" + sub, L"HardwareInformation.qwMemorySize", qw)) {
                    if (qw > max_bytes) max_bytes = qw;
                }
            }
            RegCloseKey(hClass);
        }
    }

    if (max_bytes == 0) vram_mb = 4096;
    else vram_mb = static_cast<int>((max_bytes + (512ULL * 1024ULL)) / (1024ULL * 1024ULL));
}

int get_gpu_vram_mb() {
    std::string name;
    int vram = 4096;
    get_gpu_info(name, vram);
    return vram;
}

std::string run_hidden_command_capture(const std::wstring& cmd_line) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return "";
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    PROCESS_INFORMATION pi{};
    std::wstring mut = cmd_line;
    std::string out;
    if (CreateProcessW(nullptr, &mut[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(hWrite);
        hWrite = nullptr;
        char buf[1024];
        DWORD rd = 0;
        while (ReadFile(hRead, buf, sizeof(buf), &rd, nullptr) && rd > 0) {
            out.append(buf, rd);
        }
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (hWrite) CloseHandle(hWrite);
    CloseHandle(hRead);
    return out;
}

int run_hidden_command(const std::wstring& cmd_line) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring mut = cmd_line;
    if (!CreateProcessW(nullptr, &mut[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return -1;
    }
    WaitForSingleObject(pi.hProcess, 15000);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

} // namespace winu
