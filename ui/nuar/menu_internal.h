
// ================================================================================
// @project     ImGui Source
// @bot         t.me/imguisource_bot
// @channel_1   t.me/ImGui_Source_FIXNEY (ImGui Source)
// @channel_2   t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Internal helpers shared by the menu translation units: palette, vector icons, fade, the per-frame state.
#pragma once
#include "anim.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "imgui.h"
#include "menu.h"

namespace nuar {
namespace ui {

inline ImU32 rgb(unsigned c, float a = 1.f) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, int(a * 255.f)); }
namespace col {
// Runtime palette (theme + accent colour, see set_theme()). Defaults = the dark theme with Nuar's blue accent.
inline unsigned window = 0x0d0d0e, header = 0x0a0a0b, glow = 0x17243b, card = 0x151517, text = 0xf7f7f8, bright = 0xe9e9eb, dim = 0xa3a4a8,
                accent = 0x4a8fff, accent_text = 0x69a2fe, toggle_off = 0x28282b, knob_off = 0xa3a4a8, knob_on = 0x001135, track = 0x3a3a3e,
                field = 0x101012, seg_sel = 0x071430, seg_unsel = 0x1d1d20, scrollbar = 0x4673bd, border = 0x18181a, button = 0x1b1b1e, popup = 0x131315,
                outline = 0x1c1c1f, field_border = 0, glow_a = 0xffffff;
inline bool light = false;
inline float round_k = 1.f;      // corner rounding factor ("Скругление")
inline float scroll_w = 12.f;    // scrollbar thumb width ("Скроллбар")
}

// ImGui sizes a font by its line height; Manrope's line height is 1.366 em, so design sizes (em) are multiplied by this
inline constexpr float kEm = 1.366f;

// Scales the alpha of every vertex added to `dl` since `begin` (whole-window and per-page fades).
inline void fade_vertices(ImDrawList* dl, int begin, float a) {
    if (a >= 0.999f) return;
    a = std::max(0.f, a);
    for (int i = begin; i < dl->VtxBuffer.Size; ++i) {
        ImDrawVert& v = dl->VtxBuffer[i];
        const ImU32 al = (v.col >> IM_COL32_A_SHIFT) & 0xFF;
        v.col = (v.col & ~IM_COL32_A_MASK) | (ImU32(float(al) * a + 0.5f) << IM_COL32_A_SHIFT);
    }
}
// Moves every vertex added to `dl` since `begin` (the slide of a sheet).
inline void shift_vertices(ImDrawList* dl, int begin, float dx, float dy) {
    if (dx == 0.f && dy == 0.f) return;
    for (int i = begin; i < dl->VtxBuffer.Size; ++i) { dl->VtxBuffer[i].pos.x += dx; dl->VtxBuffer[i].pos.y += dy; }
}
inline float ease_out(float t) { t = std::clamp(t, 0.f, 1.f); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// ---- vector icons (stroke style like the originals) ----
inline void icon_chevron_r(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) { dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - s * 0.3f, c.y - s * 0.6f}, {c.x + s * 0.3f, c.y}, {c.x - s * 0.3f, c.y + s * 0.6f}}}.data(), 3, col, 0, th); }
inline void icon_chevron_d(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) { dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - s * 0.6f, c.y - s * 0.3f}, {c.x, c.y + s * 0.3f}, {c.x + s * 0.6f, c.y - s * 0.3f}}}.data(), 3, col, 0, th); }
inline void icon_arrow_l(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddLine({c.x - s, c.y}, {c.x + s, c.y}, col, th);
    dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - s * 0.1f, c.y - s * 0.9f}, {c.x - s, c.y}, {c.x - s * 0.1f, c.y + s * 0.9f}}}.data(), 3, col, 0, th);
}
inline void icon_eye(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    ImVec2 p[24]; int n = 0;
    for (int i = 0; i <= 11; ++i) { float t = float(i) / 11.f; p[n++] = {c.x - s + 2 * s * t, c.y - s * 0.62f * std::sin(t * 3.14159f)}; }
    for (int i = 10; i >= 1; --i) { float t = float(i) / 11.f; p[n++] = {c.x - s + 2 * s * t, c.y + s * 0.62f * std::sin(t * 3.14159f)}; }
    dl->AddPolyline(p, n, col, ImDrawFlags_Closed, th);
    dl->AddCircle(c, s * 0.3f, col, 20, th);
}
inline void icon_save(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddRect({c.x - s, c.y - s}, {c.x + s, c.y + s}, col, s * 0.28f, 0, th);
    dl->AddCircle({c.x, c.y + s * 0.22f}, s * 0.34f, col, 16, th);
    dl->AddLine({c.x - s * 0.45f, c.y - s}, {c.x - s * 0.45f, c.y - s * 0.45f}, col, th);
    dl->AddLine({c.x - s * 0.45f, c.y - s * 0.45f}, {c.x + s * 0.2f, c.y - s * 0.45f}, col, th);
}
inline void icon_gear(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    ImVec2 p[48]; int n = 0;
    for (int i = 0; i < 8; ++i) for (int k = 0; k < 6; ++k) {
        const float a = (float(i) * 6 + float(k)) / 48.f * 6.28318f, r = (k == 0 || k == 1 || k == 2) ? s : s * 0.8f;
        p[n++] = {c.x + std::cos(a) * r, c.y + std::sin(a) * r};
    }
    dl->AddPolyline(p, n, col, ImDrawFlags_Closed, th);
    dl->AddCircle(c, s * 0.34f, col, 18, th);
}
inline void icon_aim(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    const float k = s, l = s * 0.5f;
    for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) {
        dl->AddLine({c.x + sx * k, c.y + sy * k}, {c.x + sx * (k - l), c.y + sy * k}, col, th);
        dl->AddLine({c.x + sx * k, c.y + sy * k}, {c.x + sx * k, c.y + sy * (k - l)}, col, th);
    }
    dl->AddLine({c.x - s * 0.3f, c.y}, {c.x + s * 0.3f, c.y}, col, th);
    dl->AddLine({c.x, c.y - s * 0.3f}, {c.x, c.y + s * 0.3f}, col, th);
}
inline void icon_sliders(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {   // three vertical lines with ring knobs (as in the original)
    const float xs[3] = {-s * 0.72f, 0.f, s * 0.72f}, ys[3] = {-s * 0.30f, s * 0.38f, -s * 0.52f};
    for (int i = 0; i < 3; ++i) {
        const float r = s * 0.26f;
        dl->AddLine({c.x + xs[i], c.y - s}, {c.x + xs[i], c.y + ys[i] - r}, col, th);
        dl->AddLine({c.x + xs[i], c.y + ys[i] + r}, {c.x + xs[i], c.y + s}, col, th);
        dl->AddCircle({c.x + xs[i], c.y + ys[i]}, r, col, 16, th);
    }
}
inline void icon_sword(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {   // blade up-right with a squared tip, diamond pommel bottom-left, short cross guard
    const float k = s / 20.f;
    auto P = [&](float x, float y) { return ImVec2{c.x + x * k, c.y + y * k}; };
    const ImVec2 poly[6] = {P(-19.3f, 12.3f), P(-11.f, 21.f), P(-3.3f, 12.7f), P(19.3f, -6.7f), P(20.f, -18.5f), P(5.f, -19.5f)};
    dl->AddPolyline(poly, 6, col, ImDrawFlags_Closed, th);
    dl->AddLine(P(-14.f, -0.7f), P(1.7f, 13.3f), col, th);
}
inline void icon_branch(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddCircle({c.x - s * 0.5f, c.y - s * 0.7f}, s * 0.22f, col, 12, th);
    dl->AddCircle({c.x + s * 0.5f, c.y - s * 0.7f}, s * 0.22f, col, 12, th);
    dl->AddCircle({c.x, c.y + s * 0.75f}, s * 0.22f, col, 12, th);
    dl->AddLine({c.x - s * 0.5f, c.y - s * 0.48f}, {c.x - s * 0.5f, c.y - s * 0.1f}, col, th);
    dl->AddLine({c.x + s * 0.5f, c.y - s * 0.48f}, {c.x + s * 0.5f, c.y - s * 0.1f}, col, th);
    dl->AddLine({c.x - s * 0.5f, c.y - s * 0.1f}, {c.x + s * 0.5f, c.y - s * 0.1f}, col, th);
    dl->AddLine({c.x, c.y - s * 0.1f}, {c.x, c.y + s * 0.53f}, col, th);
}
inline void icon_refresh(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {   // two arrows chasing each other
    dl->PathArcTo(c, s, -0.35f, 2.55f, 20); dl->PathStroke(col, 0, th);
    dl->PathArcTo(c, s, 2.79f, 5.69f, 20); dl->PathStroke(col, 0, th);
    auto head = [&](float ang) { const ImVec2 p{c.x + std::cos(ang) * s, c.y + std::sin(ang) * s}; const ImVec2 t{-std::sin(ang), std::cos(ang)}, n{std::cos(ang), std::sin(ang)};
        dl->AddLine(p, {p.x - t.x * s * 0.5f - n.x * s * 0.45f, p.y - t.y * s * 0.5f - n.y * s * 0.45f}, col, th); dl->AddLine(p, {p.x - t.x * s * 0.5f + n.x * s * 0.45f, p.y - t.y * s * 0.5f + n.y * s * 0.45f}, col, th); };
    head(2.55f); head(5.69f);
}
inline void icon_plus(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) { dl->AddLine({c.x - s, c.y}, {c.x + s, c.y}, col, th); dl->AddLine({c.x, c.y - s}, {c.x, c.y + s}, col, th); }
inline void icon_close(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) { dl->AddLine({c.x - s, c.y - s}, {c.x + s, c.y + s}, col, th); dl->AddLine({c.x - s, c.y + s}, {c.x + s, c.y - s}, col, th); }
inline void icon_download(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {   // arrow down into a tray
    dl->AddLine({c.x, c.y - s}, {c.x, c.y + s * 0.4f}, col, th);
    dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - s * 0.5f, c.y - s * 0.1f}, {c.x, c.y + s * 0.45f}, {c.x + s * 0.5f, c.y - s * 0.1f}}}.data(), 3, col, 0, th);
    dl->AddPolyline(std::array<ImVec2, 4>{{{c.x - s, c.y + s * 0.3f}, {c.x - s, c.y + s}, {c.x + s, c.y + s}, {c.x + s, c.y + s * 0.3f}}}.data(), 4, col, 0, th);
}
inline void icon_upload(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddLine({c.x, c.y + s * 0.4f}, {c.x, c.y - s}, col, th);
    dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - s * 0.5f, c.y - s * 0.45f}, {c.x, c.y - s}, {c.x + s * 0.5f, c.y - s * 0.45f}}}.data(), 3, col, 0, th);
    dl->AddPolyline(std::array<ImVec2, 4>{{{c.x - s, c.y + s * 0.3f}, {c.x - s, c.y + s}, {c.x + s, c.y + s}, {c.x + s, c.y + s * 0.3f}}}.data(), 4, col, 0, th);
}
inline void icon_pencil(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    const ImVec2 q[4] = {{c.x + s * 0.95f, c.y - s * 0.45f}, {c.x + s * 0.45f, c.y - s * 0.95f}, {c.x - s * 0.85f, c.y + s * 0.35f}, {c.x - s * 0.35f, c.y + s * 0.85f}};
    dl->AddPolyline(q, 4, col, ImDrawFlags_Closed, th);
    dl->AddLine({c.x - s * 0.85f, c.y + s * 0.35f}, {c.x - s * 1.0f, c.y + s * 1.0f}, col, th); dl->AddLine({c.x - s * 1.0f, c.y + s * 1.0f}, {c.x - s * 0.35f, c.y + s * 0.85f}, col, th);
}
inline void icon_share(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    const ImVec2 a{c.x + s * 0.8f, c.y - s * 0.75f}, b{c.x - s * 0.8f, c.y}, d{c.x + s * 0.8f, c.y + s * 0.75f};
    dl->AddLine(a, b, col, th); dl->AddLine(b, d, col, th);
    dl->AddCircle(a, s * 0.32f, col, 14, th); dl->AddCircle(b, s * 0.32f, col, 14, th); dl->AddCircle(d, s * 0.32f, col, 14, th);
}
inline void icon_trash(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddLine({c.x - s, c.y - s * 0.6f}, {c.x + s, c.y - s * 0.6f}, col, th);
    dl->AddPolyline(std::array<ImVec2, 4>{{{c.x - s * 0.75f, c.y - s * 0.6f}, {c.x - s * 0.6f, c.y + s}, {c.x + s * 0.6f, c.y + s}, {c.x + s * 0.75f, c.y - s * 0.6f}}}.data(), 4, col, 0, th);
    dl->AddPolyline(std::array<ImVec2, 4>{{{c.x - s * 0.35f, c.y - s * 0.6f}, {c.x - s * 0.35f, c.y - s}, {c.x + s * 0.35f, c.y - s}, {c.x + s * 0.35f, c.y - s * 0.6f}}}.data(), 4, col, 0, th);
    dl->AddLine({c.x - s * 0.25f, c.y - s * 0.2f}, {c.x - s * 0.25f, c.y + s * 0.6f}, col, th * 0.8f); dl->AddLine({c.x + s * 0.25f, c.y - s * 0.2f}, {c.x + s * 0.25f, c.y + s * 0.6f}, col, th * 0.8f);
}
inline void icon_copy(ImDrawList* dl, ImVec2 c, float s, ImU32 col, float th) {
    dl->AddRect({c.x - s * 0.35f, c.y - s * 0.35f}, {c.x + s, c.y + s}, col, s * 0.2f, 0, th);
    dl->AddPolyline(std::array<ImVec2, 4>{{{c.x - s * 0.2f, c.y - s * 0.35f - 0.f}, {c.x - s * 0.2f, c.y - s}, {c.x + s * 0.1f, c.y - s}, {c.x + s * 0.1f, c.y - s}}}.data(), 2, col, 0, th);
    dl->AddRect({c.x - s, c.y - s}, {c.x + s * 0.35f, c.y + s * 0.35f}, col, s * 0.2f, 0, th);
}
inline void logo_n(ImDrawList* dl, ImVec2 p, float s) {   // the "N" mark (tinted with the accent colour)
    const unsigned ac = col::accent;
    auto tint = [&](float k) { return IM_COL32(int(float((ac >> 16) & 255) * k), int(float((ac >> 8) & 255) * k), int(float(ac & 255) * k), 255); };
    const ImU32 a = tint(1.f), b = tint(0.8f);
    dl->AddQuadFilled({p.x, p.y + s}, {p.x, p.y + s * 0.15f}, {p.x + s * 0.28f, p.y + s * 0.15f}, {p.x + s * 0.28f, p.y + s}, b);
    dl->AddQuadFilled({p.x + s * 0.72f, p.y}, {p.x + s * 1.0f, p.y}, {p.x + s * 1.0f, p.y + s * 0.85f}, {p.x + s * 0.72f, p.y + s * 0.85f}, a);
    dl->AddQuadFilled({p.x, p.y + s * 0.15f}, {p.x + s * 0.28f, p.y + s * 0.15f}, {p.x + s * 1.0f, p.y + s * 0.85f}, {p.x + s * 0.72f, p.y + s * 0.85f}, a);
}


// Applies the theme (dark/light) and the accent colour to the palette.
void set_theme(bool light_theme, unsigned accent_rgb);

}  // namespace ui

struct Menu::Frame {
    ImVec2 display{};
    float u = 1.f;                    // pixels per design pixel (display height / 1272, times the menu scale)
    ImDrawList* dl = nullptr;
    ImVec2 wmin{}, wmax{};            // window rect
    ImVec2 vmin{}, vmax{};            // scrolling content view
    float scroll = 0.f;
    float content_h = 0.f;
    Action action = Action::None;
    uint64_t now = 0;
    ImGuiIO* io = nullptr;
};

}  // namespace nuar
