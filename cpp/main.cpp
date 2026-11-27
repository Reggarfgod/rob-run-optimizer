#include "optimizer_core.hpp"

#include <commctrl.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

namespace {

constexpr UINT WM_APP_LOG = WM_APP + 1;
constexpr UINT WM_APP_DONE = WM_APP + 2;

const wchar_t* kAppVersion = L"v1.0.0";
const wchar_t* kGithubUrl = L"https://github.com/Reggarf/rob-run-optimizer";

enum WidgetId : int {
    W_NONE = 0,
    W_HEADER_RES,
    W_HEADER_THEME,
    W_CARD_POTATO,
    W_CARD_COMP,
    W_CARD_LATENCY,
    W_CARD_REVERT,
    W_BTN_APPLY,
    W_BTN_REFRESH,
    W_BTN_CLOSE_APPS,
    W_DROP_FULLSCREEN,
    W_DROP_VRAM,
    W_FOOT_FAQ,
    W_FOOT_SYSTEM,
    W_FOOT_REVERT,
    W_FOOT_GITHUB
};

enum MenuCmdId : int {
    M_RES_AUTO = 2001,
    M_RES_1080,
    M_RES_1440,
    M_RES_900,
    M_RES_720,
    M_RES_1440S,
    M_FS_EXCL = 2101,
    M_FS_BORD,
    M_VRAM_AUTO = 2201,
    M_VRAM_512,
    M_VRAM_1024,
    M_VRAM_2048,
    M_VRAM_3072
};

constexpr int IDC_EDIT_RES = 301;
constexpr int IDC_EDIT_LOG = 302;

struct RectFBox {
    int id = W_NONE;
    Gdiplus::RectF r;
};

struct Theme {
    COLORREF bg;
    COLORREF card;
    COLORREF card_alt;
    COLORREF border;
    COLORREF border_active;
    COLORREF divider;
    COLORREF text;
    COLORREF text_muted;
    COLORREF cta_bg;
    COLORREF cta_fg;
    COLORREF input_bg;
    COLORREF status_ok;
    COLORREF status_warn;
};

constexpr Theme kDarkTheme{
    RGB(10, 10, 12),     // bg
    RGB(18, 18, 21),     // card
    RGB(24, 24, 29),     // card_alt
    RGB(38, 38, 45),     // border
    RGB(234, 236, 239),  // border_active
    RGB(30, 30, 36),     // divider
    RGB(242, 243, 247),  // text
    RGB(122, 125, 136),  // text_muted
    RGB(212, 214, 220),  // cta_bg
    RGB(17, 17, 20),     // cta_fg
    RGB(14, 14, 17),     // input_bg
    RGB(74, 222, 128),   // status_ok
    RGB(250, 204, 21)    // status_warn
};

constexpr Theme kLightTheme{
    RGB(243, 244, 246),  // bg
    RGB(255, 255, 255),  // card
    RGB(246, 247, 249),  // card_alt
    RGB(218, 221, 228),  // border
    RGB(24, 24, 27),     // border_active
    RGB(228, 230, 235),  // divider
    RGB(17, 17, 20),     // text
    RGB(107, 114, 128),  // text_muted
    RGB(24, 24, 27),     // cta_bg
    RGB(255, 255, 255),  // cta_fg
    RGB(250, 250, 252),  // input_bg
    RGB(22, 163, 74),    // status_ok
    RGB(217, 119, 6)     // status_warn
};

inline Gdiplus::Color gp(COLORREF c, BYTE a = 255) {
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

void add_round_rect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float rad) {
    float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fill_round_rect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, Gdiplus::Color fill) {
    Gdiplus::GraphicsPath p;
    add_round_rect(p, r, rad);
    Gdiplus::SolidBrush br(fill);
    g.FillPath(&br, &p);
}

void stroke_round_rect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, Gdiplus::Color stroke, float w = 1.0f) {
    Gdiplus::GraphicsPath p;
    add_round_rect(p, r, rad);
    Gdiplus::Pen pen(stroke, w);
    g.DrawPath(&pen, &p);
}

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
    bool rob_running = false;
    bool steam_running = false;

    int selected_card = W_CARD_POTATO;
    int hover_id = W_NONE;

    std::string res_choice = "Auto";
    bool exclusive_fs = true;
    int vram_override_mb = 0; // 0 = Auto (DXGI)

    std::vector<RectFBox> hit_boxes;
    Gdiplus::RectF res_input_box{};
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
    st.rob_running = winu::is_process_running(L"rob run.exe");
    st.steam_running = winu::is_process_running(L"steam.exe");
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

    if (st.selected_card == W_CARD_POTATO) {
        run_async("Apply Potato Max FPS", [res_txt, excl, vram]() {
            robopt::UserOptions opts;
            opts.profile = robopt::Profile::Potato;
            opts.custom_resolution = res_txt;
            opts.exclusive_fullscreen = excl;
            opts.vram_budget_override_mb = vram;
            robopt::apply_user_optimization(opts, st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_COMP) {
        run_async("Apply Competitive Max FPS", [res_txt, excl, vram]() {
            robopt::UserOptions opts;
            opts.profile = robopt::Profile::Competitive;
            opts.custom_resolution = res_txt;
            opts.exclusive_fullscreen = excl;
            opts.vram_budget_override_mb = vram;
            robopt::apply_user_optimization(opts, st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_LATENCY) {
        run_async("Apply Network & System Latency Tweaks (UAC)", []() {
            robopt::apply_admin_tweaks(st.backup_root, post_log);
        });
    } else if (st.selected_card == W_CARD_REVERT) {
        if (MessageBoxW(st.hwnd,
                        L"Revert all ROB RUN optimizations (game settings, Windows GPU/Game Mode, power plan, network adapter, and admin tweaks)?",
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

    // Header
    float hdr_h = 52.0f;
    st.hit_boxes.push_back({W_HEADER_THEME, Gdiplus::RectF(pad + w - 66.0f, pad + 11.0f, 54.0f, 30.0f)});
    st.hit_boxes.push_back({W_HEADER_RES, Gdiplus::RectF(pad + w - 156.0f, pad + 11.0f, 82.0f, 30.0f)});

    // Section 1: 2x2 profile cards
    float sec1_y = pad + hdr_h + 16.0f;
    float card_y0 = sec1_y + 22.0f;
    float gap = 10.0f;
    float card_w = (w - gap) / 2.0f;
    float card_h = 62.0f;
    st.hit_boxes.push_back({W_CARD_POTATO, Gdiplus::RectF(pad, card_y0, card_w, card_h)});
    st.hit_boxes.push_back({W_CARD_COMP, Gdiplus::RectF(pad + card_w + gap, card_y0, card_w, card_h)});
    st.hit_boxes.push_back({W_CARD_LATENCY, Gdiplus::RectF(pad, card_y0 + card_h + gap, card_w, card_h)});
    st.hit_boxes.push_back({W_CARD_REVERT, Gdiplus::RectF(pad + card_w + gap, card_y0 + card_h + gap, card_w, card_h)});

    // Section 2: Custom resolution + Apply
    float sec2_y = card_y0 + (card_h * 2.0f + gap) + 18.0f;
    float input_y = sec2_y + 22.0f;
    float apply_w = 78.0f;
    float input_w = w - apply_w - 8.0f;
    float input_h = 38.0f;
    st.res_input_box = Gdiplus::RectF(pad, input_y, input_w, input_h);
    st.hit_boxes.push_back({W_BTN_APPLY, Gdiplus::RectF(pad + input_w + 8.0f, input_y, apply_w, input_h)});

    // Section 3: System & Latency card
    float footer_h = 46.0f;
    float footer_y = static_cast<float>(ch) - pad - footer_h;
    float sys_y = input_y + input_h + 16.0f;
    float sys_h = std::max(210.0f, footer_y - sys_y - 12.0f);

    float inner_x = pad + 14.0f;
    float inner_w = w - 28.0f;
    float btn_row_y = sys_y + 38.0f;
    float ref_w = 82.0f;
    st.hit_boxes.push_back({W_BTN_REFRESH, Gdiplus::RectF(inner_x, btn_row_y, ref_w, 36.0f)});
    st.hit_boxes.push_back({W_BTN_CLOSE_APPS, Gdiplus::RectF(inner_x + ref_w + 10.0f, btn_row_y, inner_w - ref_w - 10.0f, 36.0f)});

    float drop_w = inner_w - 94.0f;
    float drop1_y = btn_row_y + 48.0f;
    float drop2_y = drop1_y + 40.0f;
    st.hit_boxes.push_back({W_DROP_FULLSCREEN, Gdiplus::RectF(inner_x + 94.0f, drop1_y, drop_w, 32.0f)});
    st.hit_boxes.push_back({W_DROP_VRAM, Gdiplus::RectF(inner_x + 94.0f, drop2_y, drop_w, 32.0f)});

    float log_y = drop2_y + 42.0f;
    float log_h = std::max(54.0f, (sys_y + sys_h - 12.0f) - log_y);
    st.log_box_rect = Gdiplus::RectF(inner_x, log_y, inner_w, log_h);

    // Footer links
    st.hit_boxes.push_back({W_FOOT_FAQ, Gdiplus::RectF(pad + 14.0f, footer_y + 8.0f, 44.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_SYSTEM, Gdiplus::RectF(pad + 64.0f, footer_y + 8.0f, 62.0f, 30.0f)});
    st.hit_boxes.push_back({W_FOOT_REVERT, Gdiplus::RectF(pad + 132.0f, footer_y + 8.0f, 58.0f, 30.0f)});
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

void draw_chevron(Gdiplus::Graphics& g, float cx, float cy, Gdiplus::Color col) {
    Gdiplus::Pen pen(col, 1.4f);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    g.DrawLine(&pen, cx - 4.0f, cy - 1.5f, cx, cy + 2.5f);
    g.DrawLine(&pen, cx, cy + 2.5f, cx + 4.0f, cy - 1.5f);
}

void draw_emblem(Gdiplus::Graphics& g, float x, float y, Gdiplus::Color col) {
    Gdiplus::SolidBrush br(col);
    Gdiplus::PointF leftWing[] = {{x, y + 3}, {x + 6, y + 6}, {x + 6, y + 11}, {x + 2, y + 9}};
    Gdiplus::PointF rightWing[] = {{x + 14, y + 3}, {x + 8, y + 6}, {x + 8, y + 11}, {x + 12, y + 9}};
    Gdiplus::PointF center[] = {{x + 7, y + 1}, {x + 9, y + 10}, {x + 7, y + 14}, {x + 5, y + 10}};
    g.FillPolygon(&br, leftWing, 4);
    g.FillPolygon(&br, rightWing, 4);
    g.FillPolygon(&br, center, 4);
}

void paint_ui(HDC hdc, int cw, int ch) {
    Gdiplus::Bitmap back(cw, ch);
    Gdiplus::Graphics g(&back);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    const Theme& t = th();
    g.Clear(gp(t.bg));

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font f_brand(&ff, 14.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_pill(&ff, 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_sec(&ff, 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_card_t(&ff, 14.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_card_s(&ff, 10.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_btn(&ff, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_ui(&ff, 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

    Gdiplus::SolidBrush br_text(gp(t.text));
    Gdiplus::SolidBrush br_muted(gp(t.text_muted));
    Gdiplus::StringFormat sf_left;
    sf_left.SetAlignment(Gdiplus::StringAlignmentNear);
    sf_left.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::StringFormat sf_center;
    sf_center.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf_center.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::StringFormat sf_right;
    sf_right.SetAlignment(Gdiplus::StringAlignmentFar);
    sf_right.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    float pad = 14.0f;
    float w = static_cast<float>(cw) - pad * 2.0f;

    auto find_box = [&](int id) -> Gdiplus::RectF {
        for (const auto& hb : st.hit_boxes) {
            if (hb.id == id) return hb.r;
        }
        return Gdiplus::RectF();
    };

    // 1. Header Card
    Gdiplus::RectF hdr_r(pad, pad, w, 52.0f);
    fill_round_rect(g, hdr_r, 12.0f, gp(t.card));
    stroke_round_rect(g, hdr_r, 12.0f, gp(t.border));
    draw_emblem(g, pad + 14.0f, pad + 18.0f, gp(t.text));
    g.DrawString(L"RobOpt", -1, &f_brand, Gdiplus::RectF(pad + 34.0f, pad, 80.0f, 52.0f), &sf_left, &br_text);

    Gdiplus::RectF ver_r(pad + 100.0f, pad + 16.0f, 48.0f, 20.0f);
    fill_round_rect(g, ver_r, 9.0f, gp(t.card_alt));
    stroke_round_rect(g, ver_r, 9.0f, gp(t.border));
    g.DrawString(kAppVersion, -1, &f_pill, ver_r, &sf_center, &br_muted);

    // Header Res dropdown pill
    Gdiplus::RectF hres_r = find_box(W_HEADER_RES);
    fill_round_rect(g, hres_r, 8.0f, gp(st.hover_id == W_HEADER_RES ? t.card_alt : t.input_bg));
    stroke_round_rect(g, hres_r, 8.0f, gp(st.hover_id == W_HEADER_RES ? t.text_muted : t.border));
    std::wstring hres_w = winu::utf8_to_wide(st.res_choice);
    g.DrawString(hres_w.c_str(), -1, &f_ui, Gdiplus::RectF(hres_r.X + 10, hres_r.Y, hres_r.Width - 24, hres_r.Height), &sf_left, &br_text);
    draw_chevron(g, hres_r.X + hres_r.Width - 13.0f, hres_r.Y + hres_r.Height / 2.0f, gp(t.text_muted));

    // Header Theme button
    Gdiplus::RectF hthm_r = find_box(W_HEADER_THEME);
    fill_round_rect(g, hthm_r, 8.0f, gp(st.hover_id == W_HEADER_THEME ? t.card_alt : t.input_bg));
    stroke_round_rect(g, hthm_r, 8.0f, gp(st.hover_id == W_HEADER_THEME ? t.text_muted : t.border));
    g.DrawString(st.dark_mode ? L"Light" : L"Dark", -1, &f_ui, hthm_r, &sf_center, &br_muted);

    // Section 1 header + line
    float sec1_y = pad + 52.0f + 16.0f;
    g.DrawString(L"O P T I M I Z A T I O N   P R O F I L E S", -1, &f_sec, Gdiplus::RectF(pad, sec1_y, 260, 16), &sf_left, &br_muted);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        g.DrawLine(&div_pen, pad + 245.0f, sec1_y + 8.0f, pad + w, sec1_y + 8.0f);
    }

    struct CardDef { int id; const wchar_t* title; const wchar_t* sub; };
    const CardDef cards[] = {
        {W_CARD_POTATO, L"Potato Max FPS", L"0.8X · AA OFF · MAX FPS"},
        {W_CARD_COMP, L"Competitive FPS", L"1.0X · NATIVE · CLEAR"},
        {W_CARD_LATENCY, L"Network Latency", L"NIC · TCP NODELAY · UAC"},
        {W_CARD_REVERT, L"Revert All", L"RESTORE · DEFAULTS"}
    };
    for (const auto& c : cards) {
        Gdiplus::RectF cr = find_box(c.id);
        bool sel = (st.selected_card == c.id);
        bool hov = (st.hover_id == c.id);
        fill_round_rect(g, cr, 10.0f, gp(hov ? t.card_alt : t.card));
        stroke_round_rect(g, cr, 10.0f, gp(sel ? t.border_active : (hov ? t.text_muted : t.border)), sel ? 1.6f : 1.0f);
        g.DrawString(c.title, -1, &f_card_t, Gdiplus::RectF(cr.X + 14, cr.Y + 11, cr.Width - 22, 22), &sf_left, &br_text);
        g.DrawString(c.sub, -1, &f_card_s, Gdiplus::RectF(cr.X + 14, cr.Y + 34, cr.Width - 22, 16), &sf_left, &br_muted);
    }

    // Section 2: Custom Resolution
    float sec2_y = st.res_input_box.Y - 22.0f;
    g.DrawString(L"C U S T O M   R E S O L U T I O N", -1, &f_sec, Gdiplus::RectF(pad, sec2_y, 230, 16), &sf_left, &br_muted);
    {
        Gdiplus::Pen div_pen(gp(t.divider), 1.0f);
        g.DrawLine(&div_pen, pad + 215.0f, sec2_y + 8.0f, pad + w, sec2_y + 8.0f);
    }

    fill_round_rect(g, st.res_input_box, 10.0f, gp(t.input_bg));
    stroke_round_rect(g, st.res_input_box, 10.0f, gp(t.border));

    Gdiplus::RectF apply_r = find_box(W_BTN_APPLY);
    Gdiplus::Color apply_bg = gp(st.busy ? t.border : t.cta_bg);
    fill_round_rect(g, apply_r, 10.0f, apply_bg);
    Gdiplus::SolidBrush br_cta_fg(gp(t.cta_fg));
    g.DrawString(st.busy ? L"..." : L"Apply", -1, &f_btn, apply_r, &sf_center, &br_cta_fg);

    // Section 3: System & Latency container
    float footer_h = 46.0f;
    float footer_y = static_cast<float>(ch) - pad - footer_h;
    float sys_y = st.res_input_box.Y + st.res_input_box.Height + 16.0f;
    float sys_h = std::max(210.0f, footer_y - sys_y - 12.0f);
    Gdiplus::RectF sys_r(pad, sys_y, w, sys_h);
    fill_round_rect(g, sys_r, 12.0f, gp(t.card));
    stroke_round_rect(g, sys_r, 12.0f, gp(t.border));

    float inner_x = pad + 14.0f;
    float inner_w = w - 28.0f;
    g.DrawString(L"S Y S T E M   &   L A T E N C Y", -1, &f_sec, Gdiplus::RectF(inner_x, sys_y + 12, 200, 16), &sf_left, &br_muted);

    bool ready = (!st.rob_running && !st.steam_running);
    const wchar_t* st_txt = ready ? L"READY" : (st.rob_running ? L"GAME OPEN" : L"STEAM OPEN");
    Gdiplus::SolidBrush br_status(gp(ready ? t.status_ok : t.status_warn));
    g.DrawString(st_txt, -1, &f_sec, Gdiplus::RectF(inner_x + inner_w - 110, sys_y + 12, 110, 16), &sf_right, &br_status);

    // Refresh & Close Apps row
    Gdiplus::RectF ref_r = find_box(W_BTN_REFRESH);
    fill_round_rect(g, ref_r, 9.0f, gp(st.hover_id == W_BTN_REFRESH ? t.card_alt : t.input_bg));
    stroke_round_rect(g, ref_r, 9.0f, gp(t.border));
    g.DrawString(L"Refresh", -1, &f_ui, ref_r, &sf_center, &br_text);

    Gdiplus::RectF close_r = find_box(W_BTN_CLOSE_APPS);
    fill_round_rect(g, close_r, 9.0f, gp(ready ? t.card_alt : t.cta_bg));
    if (ready) stroke_round_rect(g, close_r, 9.0f, gp(t.border));
    Gdiplus::SolidBrush br_close_fg(gp(ready ? t.text_muted : t.cta_fg));
    g.DrawString(ready ? L"Game & Steam Closed" : L"Close Game & Steam", -1, &f_btn, close_r, &sf_center, &br_close_fg);

    // Option dropdown rows
    Gdiplus::RectF d1 = find_box(W_DROP_FULLSCREEN);
    Gdiplus::RectF d2 = find_box(W_DROP_VRAM);
    g.DrawString(L"Fullscreen", -1, &f_ui, Gdiplus::RectF(inner_x, d1.Y, 90, d1.Height), &sf_left, &br_muted);
    fill_round_rect(g, d1, 8.0f, gp(st.hover_id == W_DROP_FULLSCREEN ? t.card_alt : t.input_bg));
    stroke_round_rect(g, d1, 8.0f, gp(t.border));
    g.DrawString(st.exclusive_fs ? L"Exclusive (Low Latency)" : L"Borderless Window", -1, &f_ui,
                 Gdiplus::RectF(d1.X + 12, d1.Y, d1.Width - 28, d1.Height), &sf_left, &br_text);
    draw_chevron(g, d1.X + d1.Width - 14.0f, d1.Y + d1.Height / 2.0f, gp(t.text_muted));

    g.DrawString(L"VRAM Budget", -1, &f_ui, Gdiplus::RectF(inner_x, d2.Y, 90, d2.Height), &sf_left, &br_muted);
    fill_round_rect(g, d2, 8.0f, gp(st.hover_id == W_DROP_VRAM ? t.card_alt : t.input_bg));
    stroke_round_rect(g, d2, 8.0f, gp(t.border));
    std::wstring vram_lbl = (st.vram_override_mb == 0)
        ? L"Auto (DXGI Detected)"
        : (std::to_wstring(st.vram_override_mb) + L" MB");
    g.DrawString(vram_lbl.c_str(), -1, &f_ui,
                 Gdiplus::RectF(d2.X + 12, d2.Y, d2.Width - 28, d2.Height), &sf_left, &br_text);
    draw_chevron(g, d2.X + d2.Width - 14.0f, d2.Y + d2.Height / 2.0f, gp(t.text_muted));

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
    draw_foot_link(W_FOOT_GITHUB, L"GitHub");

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
        AppendMenuW(menu, MF_STRING, M_RES_900, L"1600x900");
        AppendMenuW(menu, MF_STRING, M_RES_720, L"1280x720");
        AppendMenuW(menu, MF_STRING, M_RES_1440S, L"1440x1080");
    } else if (widget_id == W_DROP_FULLSCREEN) {
        AppendMenuW(menu, MF_STRING, M_FS_EXCL, L"Exclusive (Low Latency)");
        AppendMenuW(menu, MF_STRING, M_FS_BORD, L"Borderless Window");
    } else if (widget_id == W_DROP_VRAM) {
        AppendMenuW(menu, MF_STRING, M_VRAM_AUTO, L"Auto (DXGI Detected)");
        AppendMenuW(menu, MF_STRING, M_VRAM_512, L"512 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_1024, L"1024 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_2048, L"2048 MB");
        AppendMenuW(menu, MF_STRING, M_VRAM_3072, L"3072 MB");
    }

    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
        case M_RES_AUTO: st.res_choice = "Auto"; SetWindowTextW(st.edit_res, L"Auto"); break;
        case M_RES_1080: st.res_choice = "1920x1080"; SetWindowTextW(st.edit_res, L"1920x1080"); break;
        case M_RES_1440: st.res_choice = "2560x1440"; SetWindowTextW(st.edit_res, L"2560x1440"); break;
        case M_RES_900:  st.res_choice = "1600x900"; SetWindowTextW(st.edit_res, L"1600x900"); break;
        case M_RES_720:  st.res_choice = "1280x720"; SetWindowTextW(st.edit_res, L"1280x720"); break;
        case M_RES_1440S: st.res_choice = "1440x1080"; SetWindowTextW(st.edit_res, L"1440x1080"); break;
        case M_FS_EXCL: st.exclusive_fs = true; break;
        case M_FS_BORD: st.exclusive_fs = false; break;
        case M_VRAM_AUTO: st.vram_override_mb = 0; break;
        case M_VRAM_512: st.vram_override_mb = 512; break;
        case M_VRAM_1024: st.vram_override_mb = 1024; break;
        case M_VRAM_2048: st.vram_override_mb = 2048; break;
        case M_VRAM_3072: st.vram_override_mb = 3072; break;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            st.hwnd = hwnd;
            refresh_brushes();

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

            RECT rc{};
            GetClientRect(hwnd, &rc);
            compute_layout(rc.right - rc.left, rc.bottom - rc.top);
            refresh_process_status();
            append_log_ui("RobOpt C++ ready. Select a profile and click Apply.");
            return 0;
        }
        case WM_SIZE: {
            compute_layout(LOWORD(lp), HIWORD(lp));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = 420;
            mmi->ptMinTrackSize.y = 640;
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
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit != st.hover_id) {
                st.hover_id = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, hit != W_NONE ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit == W_HEADER_THEME) {
                st.dark_mode = !st.dark_mode;
                refresh_brushes();
                InvalidateRect(hwnd, nullptr, TRUE);
                InvalidateRect(st.edit_res, nullptr, TRUE);
                InvalidateRect(st.edit_log, nullptr, TRUE);
            } else if (hit == W_HEADER_RES || hit == W_DROP_FULLSCREEN || hit == W_DROP_VRAM) {
                show_popup_menu(hwnd, hit);
            } else if (hit == W_CARD_POTATO || hit == W_CARD_COMP || hit == W_CARD_LATENCY || hit == W_CARD_REVERT) {
                st.selected_card = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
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
            } else if (hit == W_FOOT_FAQ) {
                MessageBoxW(hwnd,
                    L"• 100% Easy Anti-Cheat safe: zero game binaries or ROB RUN_Data files are modified.\n"
                    L"• One-time setup: nothing runs on every Steam launch.\n"
                    L"• High latency / mouse stutter? Lower mouse polling rate to 1000 Hz or 500 Hz, pause Wallpaper Engine, and test direct Ethernet without NoPing.\n"
                    L"• GPU Control Panel: Low Latency Mode = Ultra, Power = Prefer Maximum Performance, VSync = Off.",
                    L"RobOpt — FAQ & Tips", MB_OK | MB_ICONINFORMATION);
            } else if (hit == W_FOOT_SYSTEM) {
                std::wstring info = winu::utf8_to_wide(robopt::get_system_summary(st.backup_root));
                MessageBoxW(hwnd, info.c_str(), L"System & Detected Paths", MB_OK | MB_ICONINFORMATION);
            } else if (hit == W_FOOT_REVERT) {
                st.selected_card = W_CARD_REVERT;
                InvalidateRect(hwnd, nullptr, FALSE);
                if (!st.busy) execute_selected_action();
            } else if (hit == W_FOOT_GITHUB) {
                ShellExecuteW(hwnd, L"open", kGithubUrl, nullptr, nullptr, SW_SHOWNORMAL);
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            int x = static_cast<short>(LOWORD(lp));
            int y = static_cast<short>(HIWORD(lp));
            int hit = hit_test_point(x, y);
            if (hit == W_CARD_POTATO || hit == W_CARD_COMP || hit == W_CARD_LATENCY || hit == W_CARD_REVERT) {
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

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        using FnDpi = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<FnDpi>(reinterpret_cast<void*>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        if (fn) fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    if (argc >= 3 && (std::wstring(argv[1]) == L"--worker-admin-apply" || std::wstring(argv[1]) == L"--worker-admin-restore")) {
        fs::path broot(argv[2]);
        fs::path log_file = broot / "backups" / "admin_worker.log";
        std::string collected;
        auto wlog = [&](const std::string& m) { collected += m + "\r\n"; };
        if (std::wstring(argv[1]) == L"--worker-admin-apply") robopt::apply_admin_tweaks_direct(broot, wlog);
        else robopt::restore_admin_tweaks_direct(broot, wlog);
        winu::write_file_bytes(log_file, collected);
        LocalFree(argv);
        CoUninitialize();
        return 0;
    }

    st.backup_root = winu::resolve_writable_backup_root();

    if (argc >= 2) {
        std::wstring arg1 = winu::to_lower_w(argv[1]);
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* fp = nullptr;
            freopen_s(&fp, "CONOUT$", "w", stdout);
        }
        auto cli_log = [](const std::string& m) {
            std::printf("%s\n", m.c_str());
            std::fflush(stdout);
            OutputDebugStringA((m + "\n").c_str());
        };
        if (arg1 == L"/potato" || arg1 == L"-potato") { robopt::apply_user_optimization(robopt::Profile::Potato, st.backup_root, cli_log); LocalFree(argv); CoUninitialize(); return 0; }
        if (arg1 == L"/competitive" || arg1 == L"-competitive") { robopt::apply_user_optimization(robopt::Profile::Competitive, st.backup_root, cli_log); LocalFree(argv); CoUninitialize(); return 0; }
        if (arg1 == L"/admin" || arg1 == L"-admin") { robopt::apply_admin_tweaks(st.backup_root, cli_log); LocalFree(argv); CoUninitialize(); return 0; }
        if (arg1 == L"/restore" || arg1 == L"-restore" || arg1 == L"/revert") { robopt::restore_all(st.backup_root, cli_log); LocalFree(argv); CoUninitialize(); return 0; }
    }
    if (argv) LocalFree(argv);

    Gdiplus::GdiplusStartupInput gsi;
    Gdiplus::GdiplusStartup(&st.gdiplus_token, &gsi, nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = L"RobOptQuickResStyleWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName,
        L"RobOpt — ROB RUN Optimizer",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 456, 706,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (st.gdiplus_token) Gdiplus::GdiplusShutdown(st.gdiplus_token);
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
