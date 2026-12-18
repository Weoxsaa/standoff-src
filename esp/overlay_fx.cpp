
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#include "overlay_fx.h"
#include "../core/penetration.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace esp {

static ImU32 pack(const Rgba& c, float alpha) {
    auto b = [](float v) { return ImU32(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return b(c.r) | (b(c.g) << 8) | (b(c.b) << 16) | (b(c.a * alpha) << 24);
}

int draw_crosshair(ImDrawList* dl, ImVec2 display, const WorldFx& fx, bool scoped) {
    if (!dl || !fx.crosshair || (fx.ch_hide_scoped && scoped)) return 0;
    if (!(display.x > 0.0f) || !(display.y > 0.0f)) return 0;
    const float u = display.y / 1080.0f;
    const ImVec2 c{display.x * 0.5f, display.y * 0.5f};
    const float size = std::clamp(fx.ch_size, 2.0f, 40.0f) * u, gap = std::clamp(fx.ch_gap, 0.0f, 20.0f) * u, th = std::clamp(fx.ch_thick, 0.5f, 6.0f) * u;
    const ImU32 col = pack(fx.ch_color, 1.0f), dark = 0xFF000000u & (pack(fx.ch_color, 1.0f) | 0x00FFFFFFu) & 0xFF000000u;
    const int before = dl->VtxBuffer.Size;
    auto line = [&](ImVec2 a, ImVec2 b) {
        if (fx.ch_outline) dl->AddLine(a, b, dark, th + 2.0f * u);
        dl->AddLine(a, b, col, th);
    };
    switch (fx.ch_shape) {
    case 1: {   // dot
        const float r = std::max(size * 0.18f, 1.0f * u);
        if (fx.ch_outline) dl->AddCircleFilled(c, r + u, dark);
        dl->AddCircleFilled(c, r, col);
        break;
    }
    case 2: {   // circle
        if (fx.ch_outline) dl->AddCircle(c, size * 0.5f + gap, dark, 0, th + 2.0f * u);
        dl->AddCircle(c, size * 0.5f + gap, col, 0, th);
        break;
    }
    case 3:     // T: left, right, bottom
        line({c.x - gap - size, c.y}, {c.x - gap, c.y});
        line({c.x + gap, c.y}, {c.x + gap + size, c.y});
        line({c.x, c.y + gap}, {c.x, c.y + gap + size});
        break;
    default:    // cross
        line({c.x - gap - size, c.y}, {c.x - gap, c.y});
        line({c.x + gap, c.y}, {c.x + gap + size, c.y});
        line({c.x, c.y - gap - size}, {c.x, c.y - gap});
        line({c.x, c.y + gap}, {c.x, c.y + gap + size});
        break;
    }
    return dl->VtxBuffer.Size > before ? 1 : 0;
}

int draw_wallbang_indicator(ImDrawList* dl, ImVec2 display, const WorldFx& fx, uint8_t status, float falloff,
                            int32_t surface_type, float thickness_m) {
    if (!dl || !fx.wallbang || status == 0 || status > 2) return 0;
    if (status == 1 && !(fx.wb_show & 1)) return 0;
    if (status == 2 && !(fx.wb_show & 2)) return 0;
    if (!(display.x > 0.0f) || !(display.y > 0.0f)) return 0;
    const float sc = std::clamp(std::isfinite(fx.wb_scale) ? fx.wb_scale : 1.0f, 0.5f, 2.0f);
    const float u = (display.y / 1080.0f) * sc;
    const float fs = std::clamp((ImGui::GetFont() ? ImGui::GetFontSize() : 16.0f) * sc, 8.0f, 64.0f);
    const float pad = std::max(fs * 0.35f, 3.0f);
    const ImVec2 c{display.x * 0.5f, display.y * 0.5f};
    const int before = dl->VtxBuffer.Size;

    // Crosshair diamond / X glyph + Nuar sub_25FEE58 surface pill below crosshair.
    const float r = 6.5f * u;
    const float th = std::max(1.5f * u, 1.0f);
    const ImU32 dark = 0xCC000000u;
    const Rgba base_col = (status == 1) ? fx.wb_color : Rgba{1.0f, 0.28f, 0.28f, fx.wb_color.a};
    const ImU32 col = pack(base_col, 1.0f);
    if (status == 1) {
        const ImVec2 pts[4] = {{c.x, c.y - r}, {c.x + r, c.y}, {c.x, c.y + r}, {c.x - r, c.y}};
        dl->AddPolyline(pts, 4, dark, ImDrawFlags_Closed, th + 2.0f * u);
        dl->AddPolyline(pts, 4, col, ImDrawFlags_Closed, th);
        const float f = std::isfinite(falloff) ? std::clamp(falloff, 0.15f, 1.0f) : 0.5f;
        dl->AddCircleFilled(c, std::max(2.0f * u * f, 1.0f), col, 8);
    } else {
        const float d = r * 0.72f;
        dl->AddLine({c.x - d, c.y - d}, {c.x + d, c.y + d}, dark, th + 2.0f * u);
        dl->AddLine({c.x - d, c.y + d}, {c.x + d, c.y - d}, dark, th + 2.0f * u);
        dl->AddLine({c.x - d, c.y - d}, {c.x + d, c.y + d}, col, th);
        dl->AddLine({c.x - d, c.y + d}, {c.x + d, c.y - d}, col, th);
    }

    // Sub-25FEE58 surface card: status + material (from off_2A31E58) + optional thickness in cm.
    if (ImFont* font = ImGui::GetFont()) {
        const char* sname = pen::surface_name(surface_type);
        char line1[96], line2[48];
        if (sname && surface_type > 0) {
            if (status == 1) std::snprintf(line1, sizeof line1, "%s · %d%%", sname, int(std::round(std::clamp(falloff, 0.0f, 1.0f) * 100.0f)));
            else std::snprintf(line1, sizeof line1, "%s · Blocked", sname);
        } else {
            if (status == 1) std::snprintf(line1, sizeof line1, "Can penetrate · %d%%", int(std::round(std::clamp(falloff, 0.0f, 1.0f) * 100.0f)));
            else std::snprintf(line1, sizeof line1, "Blocked");
        }
        const bool has_thick = std::isfinite(thickness_m) && thickness_m > 0.005f;
        if (has_thick) {
            const long cm = std::clamp(std::lround(thickness_m * 100.0f), 1L, 100000L);
            std::snprintf(line2, sizeof line2, "%ld cm", cm);
        } else line2[0] = '\0';

        const ImVec2 sz1 = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, line1);
        const ImVec2 sz2 = has_thick ? font->CalcTextSizeA(fs, FLT_MAX, 0.0f, line2) : ImVec2{0, 0};
        const float max_w = std::max(sz1.x, sz2.x);
        const float box_w = max_w + pad * 2.0f;
        const float box_h = sz1.y + (has_thick ? sz2.y + pad * 0.25f : 0.0f) + pad * 2.0f;
        const float x0 = c.x - box_w * 0.5f;
        const float y_raw = c.y + fs * 2.75f;
        const float y0 = std::clamp(y_raw, 2.0f, std::max(2.0f, display.y - box_h - 2.0f));
        dl->AddRectFilled({x0, y0}, {x0 + box_w, y0 + box_h}, IM_COL32(8, 10, 14, 190), pad);
        dl->AddRect({x0, y0}, {x0 + box_w, y0 + box_h}, pack(base_col, 0.45f), pad, 0, 1.0f);
        auto txt = [&](float tx, float ty, const char* s) {
            dl->AddText(font, fs, {tx + 1.0f, ty + 1.0f}, IM_COL32(0, 0, 0, 200), s);
            dl->AddText(font, fs, {tx, ty}, col, s);
        };
        txt(x0 + (box_w - sz1.x) * 0.5f, y0 + pad, line1);
        if (has_thick) txt(x0 + (box_w - sz2.x) * 0.5f, y0 + pad + sz1.y + pad * 0.25f, line2);
    }
    return dl->VtxBuffer.Size > before ? 1 : 0;
}

int draw_radar(ImDrawList* dl, ImVec2 display, const WorldFx& fx, const VisualsConfig& cfg, const WorldSnapshot& snap) {
    if (!dl || !fx.radar || !snap.local_pose_valid) return 0;
    if (!(display.x > 0.0f) || !(display.y > 0.0f)) return 0;
    if (!std::isfinite(snap.local_pos.x) || !std::isfinite(snap.local_pos.z) || !std::isfinite(snap.local_yaw_rad)) return 0;
    const float u = display.y / 1080.0f;
    const float size = 180.0f * u;
    const float pad = 22.0f * u;
    const ImVec2 tl{pad, pad};
    const ImVec2 br{tl.x + size, tl.y + size};
    const ImVec2 center{tl.x + size * 0.5f, tl.y + size * 0.5f};
    const float half = size * 0.5f - 6.0f * u;
    const float range_m = 45.0f;  // metres from center to radar border
    const int before = dl->VtxBuffer.Size;

    dl->AddRectFilled(tl, br, 0xB810141Au, 8.0f * u);
    dl->AddRect(tl, br, 0xCC3C4858u, 8.0f * u, 0, std::max(1.5f * u, 1.0f));
    dl->AddLine({center.x, tl.y + 4.0f * u}, {center.x, br.y - 4.0f * u}, 0x33FFFFFFu, 1.0f);
    dl->AddLine({tl.x + 4.0f * u, center.y}, {br.x - 4.0f * u, center.y}, 0x33FFFFFFu, 1.0f);
    // Local FOV cone
    const float fov_h = half * 0.85f;
    dl->AddLine(center, {center.x - fov_h * 0.65f, center.y - fov_h}, 0x44FFFFFFu, 1.0f);
    dl->AddLine(center, {center.x + fov_h * 0.65f, center.y - fov_h}, 0x44FFFFFFu, 1.0f);

    const float cy = std::cos(snap.local_yaw_rad);
    const float sy = std::sin(snap.local_yaw_rad);
    auto pack_cfg = [](const ColorCfg& cc) -> ImU32 {
        auto b = [](float v) { return ImU32(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
        return b(cc.r) | (b(cc.g) << 8) | (b(cc.b) << 16) | (b(cc.a) << 24);
    };

    for (const PlayerEsp& p : snap.players) {
        if (p.is_local || !p.alive) continue;
        if (p.teammate && !cfg.include_teammates) continue;
        if (cfg.only_visible && !p.visible) continue;
        const float dx = p.feet.x - snap.local_pos.x;
        const float dz = p.feet.z - snap.local_pos.z;
        if (!std::isfinite(dx) || !std::isfinite(dz)) continue;
        // Unity LH world: forward = (sin(yaw), 0, cos(yaw)), right = (cos(yaw), 0, -sin(yaw)).
        const float right_m = dx * cy - dz * sy;
        const float fwd_m = dx * sy + dz * cy;
        float px = (right_m / range_m) * half;
        float py = -(fwd_m / range_m) * half;
        const float lim = half;
        const float max_abs = std::max(std::fabs(px), std::fabs(py));
        if (max_abs > lim) {
            px *= lim / max_abs;
            py *= lim / max_abs;
        }
        const ImVec2 dot{center.x + px, center.y + py};
        const ColorCfg& cc = p.teammate ? cfg.ally_color
            : (p.visible ? cfg.enemy_box_visible_color : cfg.enemy_box_hidden_color);
        const float r = std::max(3.5f * u, 2.0f);
        dl->AddCircleFilled(dot, r + 1.0f, 0xCC000000u, 10);
        dl->AddCircleFilled(dot, r, pack_cfg(cc), 10);
    }
    // Local player chevron at center
    const float lr = std::max(4.5f * u, 2.5f);
    dl->AddTriangleFilled({center.x, center.y - lr}, {center.x - lr * 0.75f, center.y + lr * 0.7f},
                          {center.x + lr * 0.75f, center.y + lr * 0.7f}, 0xFFFFFFFFu);
    return dl->VtxBuffer.Size > before ? 1 : 0;
}

void Weather::spawn(P& p, ImVec2 d, bool anywhere, const WorldFx& fx) {
    const float W = d.x, H = d.y;
    p.x = rnd() * W * 1.2f - W * 0.1f;
    p.y = anywhere ? rnd() * H : -rnd() * 0.1f * H;
    p.phase = rnd() * 6.2831853f;
    p.scale = 0.6f + rnd() * 0.8f;
    const float wind = std::clamp(fx.weather_wind, 0.0f, 5.0f) * 0.035f * W;                 // px/s per m/s of wind
    const float dir = fx.weather_wind_dir * 0.01745329f;
    const float wx = std::cos(dir) * wind;
    switch (fx.weather_type) {
    case 1: p.vy = H * (0.9f + 0.5f * p.scale); p.vx = wx - 0.08f * W * 0.2f; break;         // rain: fast, slanted
    case 2: p.vy = H * 0.01f * (rnd() - 0.5f); p.vx = wx * 0.6f + W * 0.02f * (rnd() - 0.3f); break;   // dust: drifts
    default: p.vy = H * 0.07f * p.scale; p.vx = wx; break;                                    // snow
    }
}

void Weather::update(float dt, ImVec2 d, const WorldFx& fx) {
    if (!fx.weather || !(d.x > 0.0f) || !(d.y > 0.0f)) { p_.clear(); type_ = -1; return; }
    if (!std::isfinite(dt) || dt < 0.0f) dt = 0.0f;
    dt = std::min(dt, 0.1f);
    const size_t want = size_t(std::clamp(fx.weather_count, 16, 1000));
    if (type_ != fx.weather_type) { p_.clear(); type_ = fx.weather_type; }
    while (p_.size() < want) { P p; spawn(p, d, true, fx); p_.push_back(p); }
    if (p_.size() > want) p_.resize(want);
    for (P& p : p_) {
        p.phase += dt * (type_ == 0 ? 1.7f : 0.9f);
        p.x += (p.vx + (type_ == 0 ? std::sin(p.phase) * d.x * 0.012f : type_ == 2 ? std::sin(p.phase * 1.3f) * d.x * 0.01f : 0.0f)) * dt;
        p.y += (p.vy + (type_ == 2 ? std::cos(p.phase) * d.y * 0.01f : 0.0f)) * dt;
        if (p.y > d.y * 1.05f || p.y < -d.y * 0.15f || p.x > d.x * 1.15f || p.x < -d.x * 0.15f) spawn(p, d, false, fx);
        if (p.y < 0.0f && p.vy < 0.0f) p.y += d.y;   // dust drifting up re-enters from the bottom
    }
}

void Weather::draw(ImDrawList* dl, ImVec2 d, const WorldFx& fx) const {
    if (!dl || !fx.weather || !(d.x > 0.0f) || !(d.y > 0.0f)) return;
    const float u = d.y / 1080.0f;
    const float r = std::clamp(fx.weather_size, 0.01f, 0.3f) * 40.0f * u;
    for (const P& p : p_) {
        if (!(p.x > -50.0f && p.x < d.x + 50.0f && p.y > -50.0f && p.y < d.y + 50.0f)) continue;
        if (type_ == 1) {   // rain: a streak along the velocity
            const float len = std::max(r * 6.0f, 6.0f * u), n = std::sqrt(p.vx * p.vx + p.vy * p.vy);
            const float ux = n > 1e-3f ? p.vx / n : 0.0f, uy = n > 1e-3f ? p.vy / n : 1.0f;
            dl->AddLine({p.x, p.y}, {p.x - ux * len * p.scale, p.y - uy * len * p.scale}, pack(fx.weather_color, fx.weather_alpha * 0.8f), std::max(1.0f, r * 0.4f));
        } else {
            dl->AddCircleFilled({p.x, p.y}, std::max(r * p.scale * (type_ == 2 ? 0.7f : 1.0f), 1.0f), pack(fx.weather_color, fx.weather_alpha * (type_ == 2 ? 0.6f : 0.9f)), 8);
        }
    }
}

}  // namespace esp
