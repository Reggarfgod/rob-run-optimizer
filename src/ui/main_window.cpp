#include "ui/main_window.hpp"

#include "optimizer/game_optimizer.hpp"
#include "optimizer/profiles.hpp"
#include "optimizer/restore_manager.hpp"
#include "optimizer/system_network.hpp"
#include "ui/theme.hpp"

#include <commctrl.h>
#include <dwmapi.h>

#include <algorithm>
#include <cwchar>
#include <string>
#include <thread>
#include <vector>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

namespace ui {

namespace {

constexpr UINT WM_APP_LOG  = WM_APP + 1;
constexpr UINT WM_APP_DONE = WM_APP + 2;
constexpr UINT_PTR IDT_WATCH_GAME = 1;

const wchar_t* kAppVersion = L"v1.7.0";
const wchar_t* kGithubUrl  = L"https://github.com/Reggarfgod/rob-run-optimizer";

enum WidgetId : int {
    W_NONE = 0,
    W_WIN_MIN,
    W_WIN_MAX,
    W_WIN_CLOSE,
    W_HEADER_RES,
    W_HEADER_THEME,
    W_CARD_POTATO,
    W_CARD_FULL_QUALITY,
    W_CARD_COMP,
    W_CARD_BOOST,
    W_CARD_REVERT,
    W_BTN_APPLY,
    W_BTN_4X3_ON,
    W_BTN_4X3_OFF,
    W_BTN_REFRESH,
    W_BTN_CLOSE_APPS,
    W_BTN_PLAY,
    W_DROP_FULLSCREEN,
    W_DROP_VRAM,
    W_DROP_SCALE,
    W_FOOT_FAQ,
    W_FOOT_SYSTEM,
    W_FOOT_REVERT,
    W_FOOT_NETRESET,
    W_FOOT_GITHUB
};

enum MenuCmdId : int {
    M_RES_AUTO = 2001,
    M_RES_1080,
    M_RES_1440,
    M_RES_UW,
    M_RES_4K,
    M_RES_900,
    M_RES_720,
    M_RES_1440S,
    M_RES_1280S,
    M_FS_EXCL = 2101,
    M_FS_BORD,
    M_VRAM_AUTO = 2201,
    M_VRAM_512,
    M_VRAM_1024,
    M_VRAM_2048,
    M_VRAM_3072,
    M_VRAM_4096,
    M_SCALE_AUTO = 2301,
    M_SCALE_50,
    M_SCALE_60,
    M_SCALE_70,
    M_SCALE_85,
    M_SCALE_100
};

constexpr int IDC_EDIT_RES  = 301;
constexpr int IDC_EDIT_LOG  = 302;
constexpr int IDI_APP_ICON  = 101;
constexpr float kTitleBarH  = 36.0f;

struct RectFBox {
    int id = W_NONE;
    Gdiplus::RectF r;
};

struct AppState {
    HWND hwnd = nullptr;
    HWND edit_res = nullptr;
    HWND edit_log = nullptr;

    HFONT font_edit = nullptr;
    HFONT font_log = nullptr;
    HBRUSH br_input = nullptr;
    HBRUSH br_log = nullptr;

    ULONG_PTR gdiplus_token = 0;

    fs::path backup_root;
    bool dark_mode = true;
    bool busy = false;
    bool tracking_mouse = false;
    bool rob_running = false;
    bool steam_running = false;
    bool display_4x3_active = false;
    bool auto_restore_armed = false;
    bool saw_game_running = false;

    int selected_card = W_CARD_POTATO;
    int hover_id = W_NONE;

    std::string res_choice = "Auto";
    bool exclusive_fs = false;
    int vram_override_mb = 0; // 0 = Auto (DXGI)
    double render_scale_override = 0.0; // 0.0 = Profile default

    std::vector<RectFBox> hit_boxes;
    Gdiplus::RectF header_card_rect{};
    Gdiplus::RectF res_input_box{};
    Gdiplus::RectF card43_rect{};
    Gdiplus::RectF log_box_rect{};
} st;

const Theme& th() {
    return st.dark_mode ? kDarkTheme : kLightTheme;
}

void refresh_brushes() {
    if (st.br_input) DeleteObject(st.br_input);
    if (st.br_log) DeleteObject(st.br_log);
    st.br_input = CreateSolidBrush(th().input_bg);
    st.br_log = CreateSolidBrush(th().input_bg);
    if (st.hwnd) {
        BOOL dark = st.dark_mode ? TRUE : FALSE;
        DwmSetWindowAttribute(st.hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    }
    if (st.edit_log) {
        static HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
        if (hUx) {
            using FnTheme = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
            static auto fn = reinterpret_cast<FnTheme>(reinterpret_cast<void*>(GetProcAddress(hUx, "SetWindowTheme")));
            if (fn) fn(st.edit_log, st.dark_mode ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        }
    }
}

void post_log(const std::string& msg) {
    if (!st.hwnd) return;
    auto* copy = new std::string(msg);
    PostMessageW(st.hwnd, WM_APP_LOG, 0, reinterpret_cast<LPARAM>(copy));
}

void append_log_ui(const std::string& msg) {
    if (!st.edit_log) return;
    std::wstring w = winu::utf8_to_wide(msg) + L"\r\n";
    int len = GetWindowTextLengthW(st.edit_log);
    SendMessageW(st.edit_log, EM_SETSEL, len, len);
    SendMessageW(st.edit_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(w.c_str()));
    SendMessageW(st.edit_log, EM_SCROLLCARET, 0, 0);
}

void refresh_process_status() {
    st.rob_running = winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"start_protected_game.exe");
    st.steam_running = winu::is_process_running(L"steam.exe");
    st.display_4x3_active = winu::is_display_stretched_4x3();
    if (st.hwnd) InvalidateRect(st.hwnd, nullptr, FALSE);
}

std::string get_res_input_text() {
    if (!st.edit_res) return st.res_choice;
    wchar_t buf[128]{};
    GetWindowTextW(st.edit_res, buf, 128);
    std::string s = winu::wide_to_utf8(buf);
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    return s.empty() ? "Auto" : s;
}

template <typename Fn>
void run_async(const std::string& label, Fn&& fn) {
    if (st.busy) return;
    st.busy = true;
    if (st.hwnd) InvalidateRect(st.hwnd, nullptr, FALSE);
    append_log_ui("=== " + label + " ===");
    std::thread([label, fn = std::forward<Fn>(fn)]() mutable {
        try {
            fn();
        } catch (const std::exception& ex) {
            post_log(std::string("[ERROR] ") + ex.what());
        } catch (...) {
            post_log("[ERROR] Unexpected failure.");
        }
        post_log("=== Done ===");
        PostMessageW(st.hwnd, WM_APP_DONE, 0, 0);
    }).detach();
}

void execute_selected_action() {
    std::string res_txt = get_res_input_text();
    bool excl = st.exclusive_fs;
    int vram = st.vram_override_mb;
    double rscale = st.render_scale_override;

    if (st.selected_card == W_CARD_POTATO) {
        run_async("Apply Potato Max FPS", [res_txt, excl, vram, rscale]() {
            robopt::UserOptions opts;
            opts.profile = robopt::Profile::Potato;
            opts.custom_resolution = res_txt;
            opts.exclusive_fullscreen = excl;
            opts.vram_budget_override_mb = vram;
            opts.render_scale_override = rscale;
            robopt::apply_user_optimization(opts, st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_FULL_QUALITY) {
        run_async("Apply Max FPS (Full Quality)", [res_txt, excl, vram, rscale]() {
            robopt::UserOptions opts;
            opts.profile = robopt::Profile::FullQuality;
            opts.custom_resolution = res_txt;
            opts.exclusive_fullscreen = excl;
            opts.vram_budget_override_mb = vram;
            opts.render_scale_override = rscale;
            robopt::apply_user_optimization(opts, st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_COMP) {
        run_async("Apply Competitive Max FPS", [res_txt, excl, vram, rscale]() {
            robopt::UserOptions opts;
            opts.profile = robopt::Profile::Competitive;
            opts.custom_resolution = res_txt;
            opts.exclusive_fullscreen = excl;
            opts.vram_budget_override_mb = vram;
            opts.render_scale_override = rscale;
            robopt::apply_user_optimization(opts, st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_BOOST) {
        run_async("Apply System FPS Boost (UAC)", []() {
            robopt::apply_admin_tweaks(st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_REVERT) {
        if (MessageBoxW(st.hwnd,
                        L"Revert all ROB RUN optimizations (game settings, display scaling, Windows GPU/Game Mode, power plan, and admin FPS tweaks)?",
                        L"Confirm Full Revert", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            run_async("Revert All Settings", []() {
                robopt::restore_all(st.backup_root, post_log);
            });
        }
    }
}

void compute_layout(int cw, int ch) {
    st.hit_boxes.clear();
    float pad = 14.0f;
    float w = static_cast<float>(cw) - pad * 2.0f;

    // Custom Window Caption Controls (top-right inside kTitleBarH strip)
    float cap_w = 34.0f;
    float cap_h = 24.0f;
    float cap_y = 7.0f;
    float cap_gap = 4.0f;
    float close_x = static_cast<float>(cw) - pad - cap_w;
    float max_x = close_x - cap_gap - cap_w;
    float min_x = max_x - cap_gap - cap_w;
    st.hit_boxes.push_back({W_WIN_MIN, Gdiplus::RectF(min_x, cap_y, cap_w, cap_h)});
    st.hit_boxes.push_back({W_WIN_MAX, Gdiplus::RectF(max_x, cap_y, cap_w, cap_h)});
    st.hit_boxes.push_back({W_WIN_CLOSE, Gdiplus::RectF(close_x, cap_y, cap_w, cap_h)});

    // Header Card
    float hdr_y = kTitleBarH + 4.0f;
    float hdr_h = 52.0f;
    st.header_card_rect = Gdiplus::RectF(pad, hdr_y, w, hdr_h);
    float theme_w = 56.0f;
    float res_w = 116.0f;
    st.hit_boxes.push_back({W_HEADER_THEME, Gdiplus::RectF(pad + w - theme_w - 12.0f, hdr_y + 11.0f, theme_w, 30.0f)});
    st.hit_boxes.push_back({W_HEADER_RES, Gdiplus::RectF(pad + w - theme_w - res_w - 20.0f, hdr_y + 11.0f, res_w, 30.0f)});

    // Section 1: 3 + 2 profile cards
    float sec1_y = hdr_y + hdr_h + 16.0f;
    float card_y0 = sec1_y + 22.0f;
    float gap3 = 8.0f;
    float gap = 10.0f;
    float card3_w = (w - gap3 * 2.0f) / 3.0f;
    float card2_w = (w - gap) / 2.0f;
    float card_h = 62.0f;
    st.hit_boxes.push_back({W_CARD_POTATO, Gdiplus::RectF(pad, card_y0, card3_w, card_h)});
    st.hit_boxes.push_back({W_CARD_FULL_QUALITY, Gdiplus::RectF(pad + card3_w + gap3, card_y0, card3_w, card_h)});
    st.hit_boxes.push_back({W_CARD_COMP, Gdiplus::RectF(pad + (card3_w + gap3) * 2.0f, card_y0, card3_w, card_h)});
    st.hit_boxes.push_back({W_CARD_BOOST, Gdiplus::RectF(pad, card_y0 + card_h + gap, card2_w, card_h)});
    st.hit_boxes.push_back({W_CARD_REVERT, Gdiplus::RectF(pad + card2_w + gap, card_y0 + card_h + gap, card2_w, card_h)});

    // Section 2: Custom resolution + Apply FPS
    float sec2_y = card_y0 + (card_h * 2.0f + gap) + 16.0f;
    float input_y = sec2_y + 20.0f;
    float apply_w = 96.0f;
    float input_w = w - apply_w - 8.0f;
    float input_h = 36.0f;
    st.res_input_box = Gdiplus::RectF(pad, input_y, input_w, input_h);
    st.hit_boxes.push_back({W_BTN_APPLY, Gdiplus::RectF(pad + input_w + 8.0f, input_y, apply_w, input_h)});

    // Section 3: Separate 4:3 Stretched (No Black Bars) card
    float c43_y = input_y + input_h + 12.0f;
    float c43_h = 72.0f;
    st.card43_rect = Gdiplus::RectF(pad, c43_y, w, c43_h);
    float inner_x = pad + 14.0f;
    float inner_w = w - 28.0f;
    float b43_w = 88.0f;
    float b43_y = c43_y + 32.0f;
    st.hit_boxes.push_back({W_BTN_4X3_OFF, Gdiplus::RectF(inner_x + inner_w - b43_w, b43_y, b43_w, 30.0f)});
    st.hit_boxes.push_back({W_BTN_4X3_ON, Gdiplus::RectF(inner_x + inner_w - b43_w * 2.0f - 8.0f, b43_y, b43_w, 30.0f)});

    // Section 4: System & Display card
    float footer_h = 46.0f;
    float footer_y = static_cast<float>(ch) - pad - footer_h;
    float sys_y = c43_y + c43_h + 12.0f;
    float sys_h = std::max(246.0f, footer_y - sys_y - 12.0f);

    float btn_row_y = sys_y + 36.0f;
    float ref_w = 76.0f;
    float play_w = 136.0f;
    float gap_btn = 8.0f;
    float close_w = inner_w - ref_w - play_w - gap_btn * 2.0f;
    st.hit_boxes.push_back({W_BTN_REFRESH, Gdiplus::RectF(inner_x, btn_row_y, ref_w, 34.0f)});
    st.hit_boxes.push_back({W_BTN_CLOSE_APPS, Gdiplus::RectF(inner_x + ref_w + gap_btn, btn_row_y, close_w, 34.0f)});
    st.hit_boxes.push_back({W_BTN_PLAY, Gdiplus::RectF(inner_x + ref_w + gap_btn + close_w + gap_btn, btn_row_y, play_w, 34.0f)});

    float label_w = 104.0f;
    float drop_w = inner_w - label_w;
    float drop1_y = btn_row_y + 42.0f;
    float drop2_y = drop1_y + 36.0f;
    float drop3_y = drop2_y + 36.0f;
    st.hit_boxes.push_back({W_DROP_FULLSCREEN, Gdiplus::RectF(inner_x + label_w, drop1_y, drop_w, 30.0f)});
    st.hit_boxes.push_back({W_DROP_VRAM, Gdiplus::RectF(inner_x + label_w, drop2_y, drop_w, 30.0f)});
    st.hit_boxes.push_back({W_DROP_SCALE, Gdiplus::RectF(inner_x + label_w, drop3_y, drop_w, 30.0f)});

    float log_y = drop3_y + 36.0f;
    float log_h = std::max(54.0f, (sys_y + sys_h - 10.0f) - log_y);
    st.log_box_rect = Gdiplus::RectF(inner_x, log_y, inner_w, log_h);

    // Footer links
    st.hit_boxes.push_back({W_FOOT_FAQ, Gdiplus::RectF(pad + 14.0f, footer_y + 8.0f, 44.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_SYSTEM, Gdiplus::RectF(pad + 64.0f, footer_y + 8.0f, 62.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_REVERT, Gdiplus::RectF(pad + 132.0f, footer_y + 8.0f, 58.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_NETRESET, Gdiplus::RectF(pad + 196.0f, footer_y + 8.0f, 74.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_GITHUB, Gdiplus::RectF(pad + w - 74.0f, footer_y + 8.0f, 62.0f, 30.0f)});

    if (st.edit_res) {
        MoveWindow(st.edit_res,
                   static_cast<int>(st.res_input_box.X + 12),
                   static_cast<int>(st.res_input_box.Y + 10),
                   static_cast<int>(st.res_input_box.Width - 24),
                   static_cast<int>(st.res_input_box.Height - 16), TRUE);
    }
    if (st.edit_log) {
        MoveWindow(st.edit_log,
                   static_cast<int>(st.log_box_rect.X + 8),
                   static_cast<int>(st.log_box_rect.Y + 6),
                   static_cast<int>(st.log_box_rect.Width - 16),
                   static_cast<int>(st.log_box_rect.Height - 12), TRUE);
    }
}

void draw_caption_icon(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& r, Gdiplus::Color col, bool maximized) {
    Gdiplus::Pen pen(col, 1.35f);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    float cx = r.X + r.Width / 2.0f;
    float cy = r.Y + r.Height / 2.0f;
    if (id == W_WIN_MIN) {
        g.DrawLine(&pen, cx - 4.5f, cy, cx + 4.5f, cy);
    } else if (id == W_WIN_MAX) {
        if (maximized) {
            g.DrawRectangle(&pen, cx - 2.5f, cy - 4.5f, 7.0f, 7.0f);
            g.DrawRectangle(&pen, cx - 4.5f, cy - 2.5f, 7.0f, 7.0f);
        } else {
            g.DrawRectangle(&pen, cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
        }
    } else if (id == W_WIN_CLOSE) {
        g.DrawLine(&pen, cx - 4.0f, cy - 4.0f, cx + 4.0f, cy + 4.0f);
        g.DrawLine(&pen, cx + 4.0f, cy - 4.0f, cx - 4.0f, cy + 4.0f);
    }
}

float measure_text_w(Gdiplus::Graphics& g, const wchar_t* txt, const Gdiplus::Font& f, const Gdiplus::StringFormat& sf) {
    Gdiplus::RectF out;
    g.MeasureString(txt, -1, &f, Gdiplus::PointF(0, 0), &sf, &out);
    return out.Width;
}

void paint_ui(HDC hdc, int cw, int ch) {
    Gdiplus::Bitmap back(cw, ch);
    Gdiplus::Graphics g(&back);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    const Theme& t = th();
    g.Clear(gp(t.bg));

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font f_title(&ff, 11.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_brand(&ff, 14.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_pill(&ff, 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_sec(&ff, 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_card_t(&ff, 14.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_card_s(&ff, 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_card3_t(&ff, 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_card3_s(&ff, 9.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_btn(&ff, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_ui(&ff, 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

    Gdiplus::SolidBrush br_text(gp(t.text));
    Gdiplus::SolidBrush br_muted(gp(t.text_muted));

    Gdiplus::StringFormat sf_left;
    sf_left.SetAlignment(Gdiplus::StringAlignmentNear);
    sf_left.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf_left.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sf_left.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

    Gdiplus::StringFormat sf_center;
    sf_center.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf_center.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf_center.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sf_center.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

    Gdiplus::StringFormat sf_right;
    sf_right.SetAlignment(Gdiplus::StringAlignmentFar);
    sf_right.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf_right.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sf_right.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

    float pad = 14.0f;
    float w = static_cast<float>(cw) - pad * 2.0f;

    auto find_box = [&](int id) -> Gdiplus::RectF {
        for (const auto& hb : st.hit_boxes) {
            if (hb.id == id) return hb.r;
        }
        return Gdiplus::RectF();
    };

    // 0. Custom Title Bar Strip
    draw_robopt_logo(g, pad, 10.0f, 18.0f, st.dark_mode);
    g.DrawString(L"ROB RUN Optimizer", -1, &f_title, Gdiplus::RectF(pad + 25.0f, 6.0f, w - 150.0f, 26.0f), &sf_left, &br_muted);
    bool is_max = (IsZoomed(st.hwnd) != FALSE);
    for (int id : {W_WIN_MIN, W_WIN_MAX, W_WIN_CLOSE}) {
        Gdiplus::RectF br = find_box(id);
        bool hov = (st.hover_id == id);
        if (hov) {
            Gdiplus::Color fill = (id == W_WIN_CLOSE) ? gp(t.close_hover) : gp(t.card_alt);
            fill_round_rect(g, br, 6.0f, fill);
        }
        Gdiplus::Color icon_col = (hov && id == W_WIN_CLOSE) ? Gdiplus::Color(255, 255, 255, 255) : gp(hov ? t.text : t.text_muted);
        draw_caption_icon(g, id, br, icon_col, is_max);
    }

    // 1. Header Card
    Gdiplus::RectF hdr_r = st.header_card_rect;
    fill_round_rect(g, hdr_r, 12.0f, gp(t.card));
    stroke_round_rect(g, hdr_r, 12.0f, gp(t.border));
    draw_robopt_logo(g, pad + 13.0f, hdr_r.Y + 15.0f, 22.0f, st.dark_mode);
    float brand_x = pad + 42.0f;
    float brand_w = measure_text_w(g, L"RobOpt", f_brand, sf_left);
    g.DrawString(L"RobOpt", -1, &f_brand, Gdiplus::RectF(brand_x, hdr_r.Y, brand_w + 6.0f, hdr_r.Height), &sf_left, &br_text);

    Gdiplus::RectF ver_r(brand_x + brand_w + 10.0f, hdr_r.Y + 16.0f, 48.0f, 20.0f);
    fill_round_rect(g, ver_r, 9.0f, gp(t.card_alt));
    stroke_round_rect(g, ver_r, 9.0f, gp(t.border));
    g.DrawString(kAppVersion, -1, &f_pill, ver_r, &sf_center, &br_muted);

    // Header Res dropdown pill
    Gdiplus::RectF hres_r = find_box(W_HEADER_RES);
    fill_round_rect(g, hres_r, 8.0f, gp(st.hover_id == W_HEADER_RES ? t.card_alt : t.input_bg));
    stroke_round_rect(g, hres_r, 8.0f, gp(st.hover_id == W_HEADER_RES ? t.text_muted : t.border));
    std::wstring hres_w = winu::utf8_to_wide(st.res_choice);
    g.DrawString(hres_w.c_str(), -1, &f_ui, Gdiplus::RectF(hres_r.X + 10.0f, hres_r.Y, hres_r.Width - 26.0f, hres_r.Height), &sf_left, &br_text);
    draw_chevron(g, hres_r.X + hres_r.Width - 13.0f, hres_r.Y + hres_r.Height / 2.0f, gp(t.text_muted));

    // Header Theme button
    Gdiplus::RectF hthm_r = find_box(W_HEADER_THEME);
    fill_round_rect(g, hthm_r, 8.0f, gp(st.hover_id == W_HEADER_THEME ? t.card_alt : t.input_bg));
    stroke_round_rect(g, hthm_r, 8.0f, gp(st.hover_id == W_HEADER_THEME ? t.text_muted : t.border));
    g.DrawString(st.dark_mode ? L"Light" : L"Dark", -1, &f_ui, hthm_r, &sf_center, &br_muted);

    // Section 1 header
    float sec1_y = hdr_r.Y + hdr_r.Height + 16.0f;
    const wchar_t* sec1_lbl = L"O P T I M I Z A T I O N   P R O F I L E S";
    float sec1_w = measure_text_w(g, sec1_lbl, f_sec, sf_left);
    g.DrawString(sec1_lbl, -1, &f_sec, Gdiplus::RectF(pad, sec1_y, sec1_w + 8.0f, 16.0f), &sf_left, &br_muted);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        float line_x = pad + sec1_w + 10.0f;
        if (line_x < pad + w) g.DrawLine(&div_pen, line_x, sec1_y + 8.0f, pad + w, sec1_y + 8.0f);
    }

    struct CardDef { int id; const wchar_t* title; const wchar_t* sub; bool compact; };
    const CardDef cards[] = {
        {W_CARD_POTATO, L"Potato Max FPS", L"0.6X \x00B7 NO FX/GRASS \x00B7 MAX", true},
        {W_CARD_FULL_QUALITY, L"Max FPS Quality", L"1.0X \x00B7 SMAA \x00B7 FULL TEX", true},
        {W_CARD_COMP, L"Competitive FPS", L"1.0X \x00B7 NO FX/GRASS \x00B7 CLEAR", true},
        {W_CARD_BOOST, L"System Boost", L"ALL GAMES \x00B7 CPU \x00B7 GPU \x00B7 TIMER", false},
        {W_CARD_REVERT, L"Revert All", L"RESTORE \x00B7 DEFAULTS", false}
    };
    for (const auto& c : cards) {
        Gdiplus::RectF cr = find_box(c.id);
        bool sel = (st.selected_card == c.id);
        bool hov = (st.hover_id == c.id);
        fill_round_rect(g, cr, 10.0f, gp(hov ? t.card_alt : t.card));
        stroke_round_rect(g, cr, 10.0f, gp(sel ? t.border_active : (hov ? t.text_muted : t.border)), sel ? 1.6f : 1.0f);
        float pad_l = c.compact ? 11.0f : 14.0f;
        float pad_w = c.compact ? 18.0f : 22.0f;
        g.DrawString(c.title, -1, c.compact ? &f_card3_t : &f_card_t, Gdiplus::RectF(cr.X + pad_l, cr.Y + 11.0f, cr.Width - pad_w, 22.0f), &sf_left, &br_text);
        g.DrawString(c.sub, -1, c.compact ? &f_card3_s : &f_card_s, Gdiplus::RectF(cr.X + pad_l, cr.Y + 34.0f, cr.Width - pad_w, 16.0f), &sf_left, &br_muted);
    }

    // Section 2: Custom Resolution + Apply FPS
    float sec2_y = st.res_input_box.Y - 20.0f;
    const wchar_t* sec2_lbl = L"F P S   R E S O L U T I O N";
    float sec2_w = measure_text_w(g, sec2_lbl, f_sec, sf_left);
    g.DrawString(sec2_lbl, -1, &f_sec, Gdiplus::RectF(pad, sec2_y, sec2_w + 8.0f, 16.0f), &sf_left, &br_muted);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        float line_x = pad + sec2_w + 10.0f;
        if (line_x < pad + w) g.DrawLine(&div_pen, line_x, sec2_y + 8.0f, pad + w, sec2_y + 8.0f);
    }

    fill_round_rect(g, st.res_input_box, 10.0f, gp(t.input_bg));
    stroke_round_rect(g, st.res_input_box, 10.0f, gp(t.border));

    Gdiplus::RectF apply_r = find_box(W_BTN_APPLY);
    Gdiplus::Color apply_bg = gp(st.busy ? t.border : t.cta_bg);
    fill_round_rect(g, apply_r, 10.0f, apply_bg);
    Gdiplus::SolidBrush br_cta_fg(gp(t.cta_fg));
    g.DrawString(st.busy ? L"..." : L"Apply FPS", -1, &f_btn, apply_r, &sf_center, &br_cta_fg);

    // Section 3: Separate 4:3 Stretched (No Black Bars) card
    float inner_x = pad + 14.0f;
    float inner_w = w - 28.0f;
    fill_round_rect(g, st.card43_rect, 12.0f, gp(t.card));
    stroke_round_rect(g, st.card43_rect, 12.0f, gp(st.display_4x3_active ? t.status_ok : t.border), st.display_4x3_active ? 1.3f : 1.0f);

    const wchar_t* lbl43_hdr = L"4 : 3   S T R E T C H E D   ( N O   B L A C K   B A R S )";
    float w43_hdr = measure_text_w(g, lbl43_hdr, f_sec, sf_left);
    g.DrawString(lbl43_hdr, -1, &f_sec, Gdiplus::RectF(inner_x, st.card43_rect.Y + 9.0f, w43_hdr + 8.0f, 16.0f), &sf_left, &br_muted);

    const wchar_t* st43_txt = st.display_4x3_active ? L"4:3 ON" : L"NATIVE";
    float st43_w = measure_text_w(g, st43_txt, f_sec, sf_right);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        float lx1 = inner_x + w43_hdr + 8.0f;
        float lx2 = inner_x + inner_w - st43_w - 8.0f;
        if (lx2 > lx1 + 6.0f) g.DrawLine(&div_pen, lx1, st.card43_rect.Y + 17.0f, lx2, st.card43_rect.Y + 17.0f);
    }
    Gdiplus::SolidBrush br43_st(gp(st.display_4x3_active ? t.status_ok : t.text_muted));
    g.DrawString(st43_txt, -1, &f_sec, Gdiplus::RectF(inner_x + inner_w - st43_w - 4.0f, st.card43_rect.Y + 9.0f, st43_w + 4.0f, 16.0f), &sf_right, &br43_st);

    int w43 = 1440, h43 = 1080, hz43 = 60;
    winu::compute_auto_4x3_resolution(w43, h43, &hz43);
    std::wstring auto43_lbl = L"Auto: " + std::to_wstring(w43) + L"x" + std::to_wstring(h43) + L" @ " + std::to_wstring(hz43) + L"Hz";
    g.DrawString(auto43_lbl.c_str(), -1, &f_ui, Gdiplus::RectF(inner_x, st.card43_rect.Y + 32.0f, inner_w - 192.0f, 30.0f), &sf_left, &br_text);

    Gdiplus::RectF b43_on = find_box(W_BTN_4X3_ON);
    bool b43on_hov = (st.hover_id == W_BTN_4X3_ON);
    fill_round_rect(g, b43_on, 8.0f, gp(st.display_4x3_active ? t.card_alt : (b43on_hov ? t.card_alt : t.input_bg)));
    stroke_round_rect(g, b43_on, 8.0f, gp(st.display_4x3_active ? t.status_ok : (b43on_hov ? t.text_muted : t.border)), st.display_4x3_active ? 1.5f : 1.0f);
    Gdiplus::SolidBrush br43_on(gp(st.display_4x3_active ? t.status_ok : t.text));
    g.DrawString(L"4:3 ON", -1, &f_btn, b43_on, &sf_center, &br43_on);

    Gdiplus::RectF b43_off = find_box(W_BTN_4X3_OFF);
    bool b43off_hov = (st.hover_id == W_BTN_4X3_OFF);
    fill_round_rect(g, b43_off, 8.0f, gp(!st.display_4x3_active ? t.card_alt : (b43off_hov ? t.card_alt : t.input_bg)));
    stroke_round_rect(g, b43_off, 8.0f, gp(!st.display_4x3_active ? t.border_active : (b43off_hov ? t.text_muted : t.border)), !st.display_4x3_active ? 1.3f : 1.0f);
    Gdiplus::SolidBrush br43_off(gp(!st.display_4x3_active ? t.text : t.text_muted));
    g.DrawString(L"4:3 OFF", -1, &f_btn, b43_off, &sf_center, &br43_off);

    // Section 4: System & Display container
    float footer_h = 46.0f;
    float footer_y = static_cast<float>(ch) - pad - footer_h;
    float sys_y = st.card43_rect.Y + st.card43_rect.Height + 12.0f;
    float sys_h = std::max(246.0f, footer_y - sys_y - 12.0f);
    Gdiplus::RectF sys_r(pad, sys_y, w, sys_h);
    fill_round_rect(g, sys_r, 12.0f, gp(t.card));
    stroke_round_rect(g, sys_r, 12.0f, gp(t.border));

    const wchar_t* sec3_lbl = L"S Y S T E M   &   D I S P L A Y";
    float sec3_w = measure_text_w(g, sec3_lbl, f_sec, sf_left);
    g.DrawString(sec3_lbl, -1, &f_sec, Gdiplus::RectF(inner_x, sys_y + 12.0f, sec3_w + 8.0f, 16.0f), &sf_left, &br_muted);

    bool ready = (!st.rob_running && !st.steam_running);
    const wchar_t* st_txt = ready ? L"READY" : (st.rob_running ? L"GAME OPEN" : L"STEAM OPEN");
    float st_w = measure_text_w(g, st_txt, f_sec, sf_right);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        float lx1 = inner_x + sec3_w + 10.0f;
        float lx2 = inner_x + inner_w - st_w - 10.0f;
        if (lx2 > lx1 + 8.0f) g.DrawLine(&div_pen, lx1, sys_y + 20.0f, lx2, sys_y + 20.0f);
    }
    Gdiplus::SolidBrush br_status(gp(ready ? t.status_ok : t.status_warn));
    g.DrawString(st_txt, -1, &f_sec, Gdiplus::RectF(inner_x + inner_w - st_w - 6.0f, sys_y + 12.0f, st_w + 6.0f, 16.0f), &sf_right, &br_status);

    // Refresh, Close Apps & Play row
    Gdiplus::RectF ref_r = find_box(W_BTN_REFRESH);
    fill_round_rect(g, ref_r, 9.0f, gp(st.hover_id == W_BTN_REFRESH ? t.card_alt : t.input_bg));
    stroke_round_rect(g, ref_r, 9.0f, gp(t.border));
    g.DrawString(L"Refresh", -1, &f_ui, ref_r, &sf_center, &br_text);

    Gdiplus::RectF close_r = find_box(W_BTN_CLOSE_APPS);
    fill_round_rect(g, close_r, 9.0f, gp(ready ? t.card_alt : t.cta_bg));
    if (ready) stroke_round_rect(g, close_r, 9.0f, gp(t.border));
    Gdiplus::SolidBrush br_close_fg(gp(ready ? t.text_muted : t.cta_fg));
    g.DrawString(ready ? L"Apps Closed" : L"Close Game & Steam", -1, &f_btn, close_r, &sf_center, &br_close_fg);

    Gdiplus::RectF play_r = find_box(W_BTN_PLAY);
    bool play_hov = (st.hover_id == W_BTN_PLAY);
    fill_round_rect(g, play_r, 9.0f, gp(play_hov ? t.card_alt : t.input_bg));
    stroke_round_rect(g, play_r, 9.0f, gp(st.display_4x3_active ? t.status_ok : t.border), st.display_4x3_active ? 1.3f : 1.0f);
    Gdiplus::SolidBrush br_play(gp(st.display_4x3_active ? t.status_ok : t.text));
    g.DrawString(st.display_4x3_active ? L"Play 4:3" : L"Play ROB RUN", -1, &f_btn, play_r, &sf_center, &br_play);

    // Option dropdown rows
    Gdiplus::RectF d1 = find_box(W_DROP_FULLSCREEN);
    Gdiplus::RectF d2 = find_box(W_DROP_VRAM);
    Gdiplus::RectF d3 = find_box(W_DROP_SCALE);
    g.DrawString(L"Fullscreen", -1, &f_ui, Gdiplus::RectF(inner_x, d1.Y, 96.0f, d1.Height), &sf_left, &br_muted);
    fill_round_rect(g, d1, 8.0f, gp(st.hover_id == W_DROP_FULLSCREEN ? t.card_alt : t.input_bg));
    stroke_round_rect(g, d1, 8.0f, gp(t.border));
    g.DrawString(st.exclusive_fs ? L"Exclusive Fullscreen (FSE)" : L"Borderless (Win11 Flip-Model)", -1, &f_ui,
                 Gdiplus::RectF(d1.X + 12.0f, d1.Y, d1.Width - 28.0f, d1.Height), &sf_left, &br_text);
    draw_chevron(g, d1.X + d1.Width - 14.0f, d1.Y + d1.Height / 2.0f, gp(t.text_muted));

    g.DrawString(L"VRAM Budget", -1, &f_ui, Gdiplus::RectF(inner_x, d2.Y, 96.0f, d2.Height), &sf_left, &br_muted);
    fill_round_rect(g, d2, 8.0f, gp(st.hover_id == W_DROP_VRAM ? t.card_alt : t.input_bg));
    stroke_round_rect(g, d2, 8.0f, gp(t.border));
    std::wstring vram_lbl = (st.vram_override_mb == 0)
        ? L"Auto (DXGI Detected)"
        : (std::to_wstring(st.vram_override_mb) + L" MB");
    g.DrawString(vram_lbl.c_str(), -1, &f_ui,
                 Gdiplus::RectF(d2.X + 12.0f, d2.Y, d2.Width - 28.0f, d2.Height), &sf_left, &br_text);
    draw_chevron(g, d2.X + d2.Width - 14.0f, d2.Y + d2.Height / 2.0f, gp(t.text_muted));

    g.DrawString(L"Render Scale", -1, &f_ui, Gdiplus::RectF(inner_x, d3.Y, 96.0f, d3.Height), &sf_left, &br_muted);
    fill_round_rect(g, d3, 8.0f, gp(st.hover_id == W_DROP_SCALE ? t.card_alt : t.input_bg));
    stroke_round_rect(g, d3, 8.0f, gp(t.border));
    std::wstring scale_lbl = L"Auto (Profile Default)";
    if (st.render_scale_override > 0.0) {
        wchar_t sbuf[32]{};
        swprintf(sbuf, 32, L"%.2fx%s", st.render_scale_override,
                 (st.render_scale_override <= 0.55 ? L" (Ultra Max FPS)" : L""));
        scale_lbl = sbuf;
    }
    g.DrawString(scale_lbl.c_str(), -1, &f_ui,
                 Gdiplus::RectF(d3.X + 12.0f, d3.Y, d3.Width - 28.0f, d3.Height), &sf_left, &br_text);
    draw_chevron(g, d3.X + d3.Width - 14.0f, d3.Y + d3.Height / 2.0f, gp(t.text_muted));

    // Log box frame
    fill_round_rect(g, st.log_box_rect, 9.0f, gp(t.input_bg));
    stroke_round_rect(g, st.log_box_rect, 9.0f, gp(t.border));

    // Footer card
    Gdiplus::RectF ftr_r(pad, footer_y, w, footer_h);
    fill_round_rect(g, ftr_r, 12.0f, gp(t.card));
    stroke_round_rect(g, ftr_r, 12.0f, gp(t.border));

    auto draw_foot_link = [&](int id, const wchar_t* label) {
        Gdiplus::RectF r = find_box(id);
        Gdiplus::SolidBrush br(gp(st.hover_id == id ? t.text : t.text_muted));
        g.DrawString(label, -1, &f_ui, r, &sf_center, &br);
    };
    draw_foot_link(W_FOOT_FAQ, L"FAQ");
    draw_foot_link(W_FOOT_SYSTEM, L"System");
    draw_foot_link(W_FOOT_REVERT, L"Revert");
    draw_foot_link(W_FOOT_NETRESET, L"Reset Net");
    draw_foot_link(W_FOOT_GITHUB, L"GitHub");

    // Subtle 1px outer frame border for frameless window crispness
    if (!is_max) {
        Gdiplus::Pen outer_pen(gp(t.border), 1.0f);
        g.DrawRectangle(&outer_pen, 0.5f, 0.5f, static_cast<float>(cw) - 1.0f, static_cast<float>(ch) - 1.0f);
    }

    Gdiplus::Graphics screen(hdc);
    screen.DrawImage(&back, 0, 0);
}

int hit_test_point(int x, int y) {
    for (const auto& hb : st.hit_boxes) {
        if (x >= hb.r.X && x <= hb.r.X + hb.r.Width && y >= hb.r.Y && y <= hb.r.Y + hb.r.Height) {
            return hb.id;
        }
    }
    return W_NONE;
}

void show_popup_menu(HWND hwnd, int widget_id) {
    Gdiplus::RectF anchor;
    for (const auto& hb : st.hit_boxes) {
        if (hb.id == widget_id) { anchor = hb.r; break; }
    }
    POINT pt{static_cast<LONG>(anchor.X), static_cast<LONG>(anchor.Y + anchor.Height + 2)};
    ClientToScreen(hwnd, &pt);

    HMENU menu = CreatePopupMenu();
    if (widget_id == W_HEADER_RES) {
        AppendMenuW(menu, MF_STRING, M_RES_AUTO, L"Auto (Native)");
        AppendMenuW(menu, MF_STRING, M_RES_1080, L"1920x1080");
        AppendMenuW(menu, MF_STRING, M_RES_1440, L"2560x1440");
        AppendMenuW(menu, MF_STRING, M_RES_UW, L"3440x1440 (Ultrawide)");
        AppendMenuW(menu, MF_STRING, M_RES_4K, L"3840x2160 (4K)");
        AppendMenuW(menu, MF_STRING, M_RES_900, L"1600x900");
        AppendMenuW(menu, MF_STRING, M_RES_720, L"1280x720");
        AppendMenuW(menu, MF_STRING, M_RES_1440S, L"1440x1080 (4:3)");
        AppendMenuW(menu, MF_STRING, M_RES_1280S, L"1280x960 (4:3)");
    } else if (widget_id == W_DROP_FULLSCREEN) {
        AppendMenuW(menu, MF_STRING, M_FS_BORD, L"Borderless (Win11 Flip-Model)");
        AppendMenuW(menu, MF_STRING, M_FS_EXCL, L"Exclusive Fullscreen (FSE)");
    } else if (widget_id == W_DROP_VRAM) {
        AppendMenuW(menu, MF_STRING, M_VRAM_AUTO, L"Auto (DXGI Detected)");
        AppendMenuW(menu, MF_STRING, M_VRAM_512, L"512 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_1024, L"1024 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_2048, L"2048 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_3072, L"3072 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_4096, L"4096 MB");
    } else if (widget_id == W_DROP_SCALE) {
        AppendMenuW(menu, MF_STRING, M_SCALE_AUTO, L"Auto (Profile Default)");
        AppendMenuW(menu, MF_STRING, M_SCALE_50, L"0.50x (Ultra Max FPS)");
        AppendMenuW(menu, MF_STRING, M_SCALE_60, L"0.60x (Potato Default)");
        AppendMenuW(menu, MF_STRING, M_SCALE_70, L"0.70x (Fast)");
        AppendMenuW(menu, MF_STRING, M_SCALE_85, L"0.85x (Balanced)");
        AppendMenuW(menu, MF_STRING, M_SCALE_100, L"1.00x (Native Sharp)");
    }

    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
        case M_RES_AUTO: st.res_choice = "Auto"; SetWindowTextW(st.edit_res, L"Auto"); break;
        case M_RES_1080: st.res_choice = "1920x1080"; SetWindowTextW(st.edit_res, L"1920x1080"); break;
        case M_RES_1440: st.res_choice = "2560x1440"; SetWindowTextW(st.edit_res, L"2560x1440"); break;
        case M_RES_UW:   st.res_choice = "3440x1440"; SetWindowTextW(st.edit_res, L"3440x1440"); break;
        case M_RES_4K:   st.res_choice = "3840x2160"; SetWindowTextW(st.edit_res, L"3840x2160"); break;
        case M_RES_900:  st.res_choice = "1600x900"; SetWindowTextW(st.edit_res, L"1600x900"); break;
        case M_RES_720:  st.res_choice = "1280x720"; SetWindowTextW(st.edit_res, L"1280x720"); break;
        case M_RES_1440S: st.res_choice = "1440x1080"; SetWindowTextW(st.edit_res, L"1440x1080"); break;
        case M_RES_1280S: st.res_choice = "1280x960"; SetWindowTextW(st.edit_res, L"1280x960"); break;
        case M_FS_EXCL: st.exclusive_fs = true; break;
        case M_FS_BORD: st.exclusive_fs = false; break;
        case M_VRAM_AUTO: st.vram_override_mb = 0; break;
        case M_VRAM_512: st.vram_override_mb = 512; break;
        case M_VRAM_1024: st.vram_override_mb = 1024; break;
        case M_VRAM_2048: st.vram_override_mb = 2048; break;
        case M_VRAM_3072: st.vram_override_mb = 3072; break;
        case M_VRAM_4096: st.vram_override_mb = 4096; break;
        case M_SCALE_AUTO: st.render_scale_override = 0.0; break;
        case M_SCALE_50:   st.render_scale_override = 0.5; break;
        case M_SCALE_60:   st.render_scale_override = 0.6; break;
        case M_SCALE_70:   st.render_scale_override = 0.7; break;
        case M_SCALE_85:   st.render_scale_override = 0.85; break;
        case M_SCALE_100:  st.render_scale_override = 1.0; break;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            st.hwnd = hwnd;
            HINSTANCE hInst = GetModuleHandleW(nullptr);
            HICON hBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
            HICON hSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
            if (hBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
            if (hSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
            refresh_brushes();

            int corner = DWMWCP_ROUND;
            DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
            MARGINS shadow{1, 1, 1, 1};
            DwmExtendFrameIntoClientArea(hwnd, &shadow);

            st.font_edit = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            st.font_log = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

            st.edit_res = CreateWindowW(L"EDIT", L"Auto",
                                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                        0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_RES)), nullptr, nullptr);
            st.edit_log = CreateWindowW(L"EDIT", L"",
                                        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                                        0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_LOG)), nullptr, nullptr);

            SendMessageW(st.edit_res, WM_SETFONT, reinterpret_cast<WPARAM>(st.font_edit), TRUE);
            SendMessageW(st.edit_log, WM_SETFONT, reinterpret_cast<WPARAM>(st.font_log), TRUE);
            refresh_brushes();

            RECT rc{};
            GetClientRect(hwnd, &rc);
            compute_layout(rc.right - rc.left, rc.bottom - rc.top);
            refresh_process_status();
            append_log_ui("RobOpt C++ ready. Select a profile and click Apply.");
            append_log_ui("Backups path: " + winu::wide_to_utf8((st.backup_root / "backups").wstring()));
            return 0;
        }
        case WM_NCCALCSIZE: {
            if (wp == TRUE) {
                if (IsZoomed(hwnd)) {
                    auto* ncp = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
                    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO mi{};
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(mon, &mi)) {
                        ncp->rgrc[0] = mi.rcWork;
                    }
                }
                return 0;
            }
            break;
        }
        case WM_NCHITTEST: {
            POINT pt{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
            ScreenToClient(hwnd, &pt);
            RECT rc{};
            GetClientRect(hwnd, &rc);

            if (!IsZoomed(hwnd)) {
                const int b = 6;
                bool left = pt.x < b;
                bool right = pt.x >= rc.right - b;
                bool top = pt.y < b;
                bool bottom = pt.y >= rc.bottom - b;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }

            int hit = hit_test_point(pt.x, pt.y);
            if (hit != W_NONE) return HTCLIENT;

            if (pt.y < static_cast<int>(kTitleBarH + 4.0f)) return HTCAPTION;
            if (pt.x >= st.header_card_rect.X && pt.x <= st.header_card_rect.X + st.header_card_rect.Width &&
                pt.y >= st.header_card_rect.Y && pt.y <= st.header_card_rect.Y + st.header_card_rect.Height) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }
        case WM_SIZE: {
            compute_layout(LOWORD(lp), HIWORD(lp));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = 476;
            mmi->ptMinTrackSize.y = 756;
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(mon, &mi)) {
                mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
                mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
                mmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
                mmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            paint_ui(hdc, rc.right - rc.left, rc.bottom - rc.top);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            HWND ctrl = reinterpret_cast<HWND>(lp);
            int id = GetDlgCtrlID(ctrl);
            if (id == IDC_EDIT_RES || id == IDC_EDIT_LOG) {
                SetTextColor(hdc, id == IDC_EDIT_LOG ? th().text_muted : th().text);
                SetBkColor(hdc, th().input_bg);
                return reinterpret_cast<LRESULT>(st.br_input);
            }
            break;
        }
        case WM_MOUSEMOVE: {
            if (!st.tracking_mouse) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
                st.tracking_mouse = true;
            }
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit != st.hover_id) {
                st.hover_id = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            bool hand = (hit != W_NONE && hit != W_WIN_MIN && hit != W_WIN_MAX && hit != W_WIN_CLOSE);
            SetCursor(LoadCursorW(nullptr, hand ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE: {
            st.tracking_mouse = false;
            if (st.hover_id != W_NONE) {
                st.hover_id = W_NONE;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_NCMOUSEMOVE: {
            if (st.hover_id != W_NONE) {
                st.hover_id = W_NONE;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            break;
        }
        case WM_LBUTTONDOWN: {
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit == W_WIN_MIN) {
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (hit == W_WIN_MAX) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            } else if (hit == W_WIN_CLOSE) {
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
            } else if (hit == W_HEADER_THEME) {
                st.dark_mode = !st.dark_mode;
                refresh_brushes();
                InvalidateRect(hwnd, nullptr, TRUE);
                InvalidateRect(st.edit_res, nullptr, TRUE);
                InvalidateRect(st.edit_log, nullptr, TRUE);
            } else if (hit == W_HEADER_RES || hit == W_DROP_FULLSCREEN || hit == W_DROP_VRAM || hit == W_DROP_SCALE) {
                show_popup_menu(hwnd, hit);
            } else if (hit == W_CARD_POTATO || hit == W_CARD_FULL_QUALITY || hit == W_CARD_COMP || hit == W_CARD_BOOST || hit == W_CARD_REVERT) {
                st.selected_card = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (hit == W_BTN_4X3_ON) {
                if (!st.busy) {
                    run_async("Apply 4:3 Stretched (ON)", []() {
                        robopt::apply_4x3_stretched(st.backup_root, true, post_log);
                    });
                }
            } else if (hit == W_BTN_4X3_OFF) {
                if (!st.busy) {
                    run_async("Turn 4:3 Stretched (OFF)", []() {
                        robopt::disable_4x3_stretched(st.backup_root, post_log);
                    });
                }
            } else if (hit == W_BTN_APPLY) {
                if (!st.busy) execute_selected_action();
            } else if (hit == W_BTN_REFRESH) {
                refresh_process_status();
                append_log_ui("[UI] Refreshed status.");
            } else if (hit == W_BTN_CLOSE_APPS) {
                if (!st.busy && (!st.rob_running && !st.steam_running)) {
                    append_log_ui("[UI] ROB RUN and Steam are already closed.");
                } else if (!st.busy) {
                    if (MessageBoxW(hwnd, L"Close ROB RUN and gracefully exit Steam now?", L"Close Game & Steam", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        run_async("Close Game & Steam", []() { winu::close_game_and_steam(post_log); });
                    }
                }
            } else if (hit == W_BTN_PLAY) {
                if (!st.busy) {
                    if (st.display_4x3_active) {
                        st.auto_restore_armed = true;
                        st.saw_game_running = false;
                        SetTimer(hwnd, IDT_WATCH_GAME, 2000, nullptr);
                        append_log_ui("[UI] Launching ROB RUN in 4:3 Stretched (native resolution auto-restores on exit).");
                    } else {
                        append_log_ui("[UI] Launching ROB RUN via Steam...");
                    }
                    ShellExecuteW(hwnd, L"open", L"steam://rungameid/4262460", nullptr, nullptr, SW_SHOWNORMAL);
                    refresh_process_status();
                }
            } else if (hit == W_FOOT_FAQ) {
                MessageBoxW(hwnd,
                    L"• 100% Easy Anti-Cheat safe: zero game binaries or ROB RUN_Data files are modified.\n"
                    L"• Pure FPS optimization: zero network, TCP, or NIC settings are ever touched.\n"
                    L"• Separate 4:3 ON / OFF: switch to auto-detected 4:3 Stretched (no black bars) or back to native 16:9 anytime.\n"
                    L"• ROB RUN + All Games: 'System Boost' tunes CPU scheduling (0x26), sub-ms timers, GPU HAGS, MMCSS & Power Throttling.\n"
                    L"• Backups are saved safely so 'Revert All' restores every setting cleanly.",
                    L"RobOpt — FAQ & Tips", MB_OK | MB_ICONINFORMATION);
            } else if (hit == W_FOOT_SYSTEM) {
                std::wstring info = winu::utf8_to_wide(robopt::get_system_summary(st.backup_root));
                MessageBoxW(hwnd, info.c_str(), L"System & Detected Paths", MB_OK | MB_ICONINFORMATION);
            } else if (hit == W_FOOT_REVERT) {
                st.selected_card = W_CARD_REVERT;
                InvalidateRect(hwnd, nullptr, FALSE);
                if (!st.busy) execute_selected_action();
            } else if (hit == W_FOOT_NETRESET) {
                if (!st.busy && MessageBoxW(hwnd,
                                            L"Reset TCP overrides (TcpAckFrequency/TCPNoDelay/TcpDelAckTicks), MMCSS NetworkThrottlingIndex (10), QoS NonBestEffortLimit, netsh TCP globals, Winsock, IP stack, and DNS cache back to Windows defaults (asks Admin UAC)?",
                                            L"Reset Network to Default", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    run_async("Reset Network to Default", []() {
                        robopt::reset_network_defaults(st.backup_root, post_log);
                    });
                }
            } else if (hit == W_FOOT_GITHUB) {
                ShellExecuteW(hwnd, L"open", kGithubUrl, nullptr, nullptr, SW_SHOWNORMAL);
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit == W_CARD_POTATO || hit == W_CARD_FULL_QUALITY || hit == W_CARD_COMP || hit == W_CARD_BOOST || hit == W_CARD_REVERT) {
                st.selected_card = hit;
                if (!st.busy) execute_selected_action();
            }
            return 0;
        }
        case WM_APP_LOG: {
            auto* s = reinterpret_cast<std::string*>(lp);
            if (s) { append_log_ui(*s); delete s; }
            return 0;
        }
        case WM_APP_DONE: {
            st.busy = false;
            refresh_process_status();
            if (st.display_4x3_active) {
                st.auto_restore_armed = true;
                st.saw_game_running = winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"start_protected_game.exe");
                SetTimer(hwnd, IDT_WATCH_GAME, 2000, nullptr);
                append_log_ui("[UI] 4:3 Stretched active! Click 'Play 4:3' or launch ROB RUN — native res auto-restores on exit (or click '4:3 OFF').");
            } else {
                KillTimer(hwnd, IDT_WATCH_GAME);
                st.auto_restore_armed = false;
                st.saw_game_running = false;
            }
            return 0;
        }
        case WM_TIMER: {
            if (wp == IDT_WATCH_GAME && st.auto_restore_armed) {
                bool alive = winu::is_process_running(L"rob run.exe") || winu::is_process_running(L"start_protected_game.exe");
                if (alive) {
                    st.saw_game_running = true;
                } else if (st.saw_game_running) {
                    KillTimer(hwnd, IDT_WATCH_GAME);
                    st.auto_restore_armed = false;
                    st.saw_game_running = false;
                    winu::restore_display_mode_native(append_log_ui);
                    refresh_process_status();
                }
            }
            return 0;
        }
        case WM_DESTROY: {
            if (st.br_input) DeleteObject(st.br_input);
            if (st.br_log) DeleteObject(st.br_log);
            if (st.font_edit) DeleteObject(st.font_edit);
            if (st.font_log) DeleteObject(st.font_log);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int run_main_window(HINSTANCE hInst, int nCmdShow, const fs::path& backup_root) {
    st.backup_root = backup_root;

    Gdiplus::GdiplusStartupInput gsi;
    Gdiplus::GdiplusStartup(&st.gdiplus_token, &gsi, nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    wc.lpszClassName = L"RobOptQuickResStyleWnd";
    RegisterClassExW(&wc);

    const int win_w = 488;
    const int win_h = 810;
    RECT wa{};
    int win_x = 120;
    int win_y = 80;
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0)) {
        win_x = wa.left + ((wa.right - wa.left) - win_w) / 2;
        win_y = wa.top + ((wa.bottom - wa.top) - win_h) / 2;
    }

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName,
        L"RobOpt — ROB RUN Optimizer",
        WS_POPUP | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
        win_x, win_y, win_w, win_h,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (st.gdiplus_token) Gdiplus::GdiplusShutdown(st.gdiplus_token);
    return static_cast<int>(msg.wParam);
}

} // namespace ui
