#pragma once

#include "common/win_utils.hpp"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>

namespace ui {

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
    COLORREF close_hover;
};

inline constexpr Theme kDarkTheme{
    RGB(10, 10, 12),     // bg
    RGB(18, 18, 21),     // card
    RGB(26, 26, 32),     // card_alt
    RGB(38, 38, 45),     // border
    RGB(234, 236, 239),  // border_active
    RGB(30, 30, 36),     // divider
    RGB(242, 243, 247),  // text
    RGB(130, 134, 146),  // text_muted
    RGB(212, 214, 220),  // cta_bg
    RGB(17, 17, 20),     // cta_fg
    RGB(14, 14, 17),     // input_bg
    RGB(74, 222, 128),   // status_ok
    RGB(250, 204, 21),   // status_warn
    RGB(220, 38, 38)     // close_hover
};

inline constexpr Theme kLightTheme{
    RGB(243, 244, 246),  // bg
    RGB(255, 255, 255),  // card
    RGB(238, 240, 244),  // card_alt
    RGB(216, 220, 228),  // border
    RGB(24, 24, 27),     // border_active
    RGB(226, 229, 235),  // divider
    RGB(17, 17, 20),     // text
    RGB(100, 108, 122),  // text_muted
    RGB(24, 24, 27),     // cta_bg
    RGB(255, 255, 255),  // cta_fg
    RGB(250, 250, 252),  // input_bg
    RGB(22, 163, 74),    // status_ok
    RGB(217, 119, 6),    // status_warn
    RGB(220, 38, 38)     // close_hover
};

inline Gdiplus::Color gp(COLORREF c, BYTE a = 255) {
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

inline void add_round_rect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float rad) {
    float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

inline void fill_round_rect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, Gdiplus::Color fill) {
    Gdiplus::GraphicsPath p;
    add_round_rect(p, r, rad);
    Gdiplus::SolidBrush br(fill);
    g.FillPath(&br, &p);
}

inline void stroke_round_rect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, Gdiplus::Color stroke, float w = 1.0f) {
    Gdiplus::GraphicsPath p;
    add_round_rect(p, r, rad);
    Gdiplus::Pen pen(stroke, w);
    g.DrawPath(&pen, &p);
}

inline void draw_chevron(Gdiplus::Graphics& g, float cx, float cy, Gdiplus::Color col) {
    Gdiplus::Pen pen(col, 1.4f);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    g.DrawLine(&pen, cx - 4.0f, cy - 1.5f, cx, cy + 2.5f);
    g.DrawLine(&pen, cx, cy + 2.5f, cx + 4.0f, cy - 1.5f);
}

inline void draw_robopt_logo(Gdiplus::Graphics& g, float x, float y, float s, bool dark_mode) {
    Gdiplus::RectF box(x, y, s, s);
    float rad = s * 0.24f;
    fill_round_rect(g, box, rad, dark_mode ? Gdiplus::Color(255, 22, 25, 32) : Gdiplus::Color(255, 24, 24, 29));
    stroke_round_rect(g, box, rad, dark_mode ? Gdiplus::Color(255, 62, 68, 84) : Gdiplus::Color(255, 58, 62, 74), std::max(1.0f, s * 0.05f));

    Gdiplus::PointF upper[] = {
        {x + s * 0.26f, y + s * 0.76f},
        {x + s * 0.26f, y + s * 0.24f},
        {x + s * 0.62f, y + s * 0.24f},
        {x + s * 0.75f, y + s * 0.37f},
        {x + s * 0.62f, y + s * 0.50f},
        {x + s * 0.43f, y + s * 0.50f},
        {x + s * 0.54f, y + s * 0.37f},
        {x + s * 0.40f, y + s * 0.37f},
        {x + s * 0.40f, y + s * 0.69f}
    };
    Gdiplus::SolidBrush br_white(Gdiplus::Color(255, 245, 247, 252));
    g.FillPolygon(&br_white, upper, 9);

    Gdiplus::PointF lower[] = {
        {x + s * 0.45f, y + s * 0.54f},
        {x + s * 0.62f, y + s * 0.54f},
        {x + s * 0.77f, y + s * 0.78f},
        {x + s * 0.59f, y + s * 0.78f}
    };
    Gdiplus::LinearGradientBrush br_mint(
        Gdiplus::PointF(x + s * 0.45f, y + s * 0.54f),
        Gdiplus::PointF(x + s * 0.77f, y + s * 0.78f),
        Gdiplus::Color(255, 74, 222, 128),
        Gdiplus::Color(255, 34, 211, 238));
    g.FillPolygon(&br_mint, lower, 4);
}

} // namespace ui
