
// ================================================================================
// Telegram:
// - Bot: https://t.me/imguisource_bot
// - ImGui Source: https://t.me/ImGui_Source_FIXNEY
// - shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

// Grenade trajectories, landing markers, off-screen arrows, and active/predicted zones.
// Derived from Nuar payload 0x2696294 (paths/endpoints/timers) and 0x267F89C (ground zones).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "core/grenades.h"
#include "draw_common.h"
#include "../game/weapon_names.h"

namespace esp {

namespace {

ImU32 zone_color(const VisualsConfig& cfg, uint8_t kind) {
    if (kind == 1) return to_u32(cfg.grenade_smoke_color);
    if (kind == 2) return to_u32(cfg.grenade_flame_color);
    return to_u32(cfg.grenade_he_radius_color);
}

void draw_zone_ring(const DrawCtx& c, const GrenadeZoneProj& z, ImU32 base_col) {
    if (z.ring.size() < 3 || z.ring.size() != z.ring_ok.size()) return;
    const size_t n = z.ring.size();
    bool all_ok = true;
    std::vector<ImVec2> poly;
    poly.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (!z.ring_ok[i] || !finite_f(z.ring[i].x) || !finite_f(z.ring[i].y)) {
            all_ok = false;
            continue;
        }
        poly.push_back(c.map(z.ring[i].x, z.ring[i].y));
    }
    if (poly.size() < 3) return;

    const float s = std::max(0.75f, c.ui_scale);
    if (all_ok && c.cfg.grenade_area_style == 1) {
        c.dl->AddConvexPolyFilled(poly.data(), int(poly.size()), col_mul_alpha(base_col, 0.28f));
    } else if (c.cfg.grenade_area_style == 2) {
        if (all_ok) c.dl->AddConvexPolyFilled(poly.data(), int(poly.size()), col_mul_alpha(base_col, 0.16f));
        for (size_t i = 0; i < n; ++i) {
            const size_t j = (i + 1) % n;
            if (!z.ring_ok[i] || !z.ring_ok[j]) continue;
            c.dl->AddLine(c.map(z.ring[i].x, z.ring[i].y), c.map(z.ring[j].x, z.ring[j].y),
                          col_mul_alpha(base_col, 0.35f), 4.5f * s);
        }
    }
    for (size_t i = 0; i < n; ++i) {
        const size_t j = (i + 1) % n;
        if (!z.ring_ok[i] || !z.ring_ok[j]) continue;
        c.dl->AddLine(c.map(z.ring[i].x, z.ring[i].y), c.map(z.ring[j].x, z.ring[j].y),
                      base_col, 2.0f * s);
    }
}

void draw_endpoint_marker(const DrawCtx& c, ImVec2 p, ImU32 col) {
    const float sz = std::clamp(c.cfg.grenade_endpoint_size, 2.0f, 12.0f) * c.ui_scale;
    const ImU32 back = col_mul_alpha(0xFF000000u, alpha01(col) * 0.85f);
    if (c.cfg.grenade_endpoint_style == 1) {
        c.dl->AddCircle(p, sz + 1.0f, back, 20, 2.0f * c.ui_scale);
        c.dl->AddCircle(p, sz, col, 20, 1.5f * c.ui_scale);
    } else if (c.cfg.grenade_endpoint_style == 2) {
        c.dl->AddLine({p.x - sz, p.y - sz}, {p.x + sz, p.y + sz}, back, 3.0f * c.ui_scale);
        c.dl->AddLine({p.x - sz, p.y + sz}, {p.x + sz, p.y - sz}, back, 3.0f * c.ui_scale);
        c.dl->AddLine({p.x - sz, p.y - sz}, {p.x + sz, p.y + sz}, col, 1.6f * c.ui_scale);
        c.dl->AddLine({p.x - sz, p.y + sz}, {p.x + sz, p.y - sz}, col, 1.6f * c.ui_scale);
    } else {
        c.dl->AddCircleFilled(p, sz * 0.65f + 1.0f, back, 16);
        c.dl->AddCircleFilled(p, sz * 0.65f, col, 16);
    }
}

}  // namespace

void draw_grenades(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.enabled || !cfg.grenade_helper) return;

    const float s = std::max(0.75f, c.ui_scale);

    // 1. Predicted and active grenade zones
    for (const GrenadeZoneProj& z : c.snap.grenade_zones) {
        if (!nade::target_allowed(uint32_t(cfg.grenade_targets), z.owner_rel)) continue;
        if (z.is_active) {
            if (z.kind == 1 && !cfg.grenade_active_smoke) continue;
            if (z.kind == 2 && !cfg.grenade_active_flame) continue;
        } else {
            if (z.kind == 0 && !cfg.grenade_he_radius) continue;
            if (z.kind == 1 && !cfg.grenade_smoke_effect) continue;
            if (z.kind == 2 && !cfg.grenade_flame_effect) continue;
        }
        const ImU32 zcol = zone_color(cfg, z.kind);
        draw_zone_ring(c, z, zcol);

        if (z.is_active && z.center_ok && finite_f(z.center.x) && finite_f(z.center.y)) {
            const ImVec2 cp = c.map(z.center.x, z.center.y);
            char lbl[48]{};
            const char* name = (z.kind == 1) ? "Smoke" : (z.kind == 2 ? "Fire" : "HE");
            if (cfg.grenade_icon && cfg.grenade_timer && z.remaining_s >= 0.0f) {
                std::snprintf(lbl, sizeof lbl, "%s %.1fs", name, z.remaining_s);
            } else if (cfg.grenade_icon) {
                std::snprintf(lbl, sizeof lbl, "%s", name);
            } else if (cfg.grenade_timer && z.remaining_s >= 0.0f) {
                std::snprintf(lbl, sizeof lbl, "%.1fs", z.remaining_s);
            }
            if (lbl[0]) {
                const ImVec2 ts = text_size(c, lbl, 0.9f * s);
                const float pad = 4.0f * s;
                c.dl->AddRectFilled({cp.x - ts.x * 0.5f - pad, cp.y - ts.y * 0.5f - pad * 0.5f},
                                    {cp.x + ts.x * 0.5f + pad, cp.y + ts.y * 0.5f + pad * 0.5f},
                                    0xB814161Bu, 4.0f * s);
                draw_text(c, {cp.x, cp.y - ts.y * 0.5f}, to_u32(cfg.grenade_timer_color), lbl, 0.9f * s, true);
            }
        }
    }

    // 2. Preview and in-flight grenade trajectories + endpoints + icons + timers + offscreen indicators
    for (const GrenadeProj& g : c.snap.grenades) {
        if (!nade::target_allowed(uint32_t(cfg.grenade_targets), g.owner_rel)) continue;

        ImU32 path_col = to_u32(cfg.grenade_path_color);
        if (cfg.grenade_distance_colors && finite_f(g.distance_m)) {
            const float lo = cfg.grenade_color_near_distance;
            const float hi = std::max(cfg.grenade_color_far_distance, lo + 0.1f);
            const float t = std::clamp((g.distance_m - lo) / (hi - lo), 0.0f, 1.0f);
            path_col = to_u32(
                lerp_clamped(cfg.grenade_near_color.r, cfg.grenade_far_color.r, t),
                lerp_clamped(cfg.grenade_near_color.g, cfg.grenade_far_color.g, t),
                lerp_clamped(cfg.grenade_near_color.b, cfg.grenade_far_color.b, t),
                lerp_clamped(cfg.grenade_near_color.a, cfg.grenade_far_color.a, t));
        }

        if (cfg.grenade_trail && g.path.size() >= 2 && g.path.size() == g.path_ok.size()) {
            const ImU32 outline = col_mul_alpha(0xFF000000u, alpha01(path_col) * 0.82f);
            for (size_t i = 0; i + 1 < g.path.size(); ++i) {
                if (!g.path_ok[i] || !g.path_ok[i + 1]) continue;
                const ImVec2 a = c.map(g.path[i].x, g.path[i].y);
                const ImVec2 b = c.map(g.path[i + 1].x, g.path[i + 1].y);
                if (!finite_f(a.x) || !finite_f(a.y) || !finite_f(b.x) || !finite_f(b.y)) continue;
                c.dl->AddLine(a, b, outline, 4.5f * s);
                c.dl->AddLine(a, b, path_col, 2.5f * s);
            }
        }

        if (cfg.grenade_endpoint && g.has_endpoint && g.endpoint_ok &&
            finite_f(g.endpoint.x) && finite_f(g.endpoint.y)) {
            draw_endpoint_marker(c, c.map(g.endpoint.x, g.endpoint.y), to_u32(cfg.grenade_endpoint_color));
        }

        const char* wname = game::weapon_name(g.weapon_id);
        if (!wname) wname = "Nade";

        if (cfg.grenade_offscreen && g.offscreen && !g.is_preview &&
            finite_f(g.offscreen_pos.x) && finite_f(g.offscreen_pos.y)) {
            const ImVec2 op = c.map(g.offscreen_pos.x, g.offscreen_pos.y);
            const float r = 10.0f * s;
            const float ang = g.offscreen_angle;
            const float ca = std::cos(ang), sa = std::sin(ang);
            const ImVec2 tip{op.x + ca * r, op.y + sa * r};
            const ImVec2 lft{op.x - ca * r * 0.6f - sa * r * 0.65f, op.y - sa * r * 0.6f + ca * r * 0.65f};
            const ImVec2 rgt{op.x - ca * r * 0.6f + sa * r * 0.65f, op.y - sa * r * 0.6f - ca * r * 0.65f};
            c.dl->AddTriangleFilled(tip, lft, rgt, path_col);
            c.dl->AddTriangle(tip, lft, rgt, 0xCC000000u, 1.2f * s);
            if (cfg.grenade_icon) {
                draw_text(c, {op.x, op.y + r * 0.9f}, path_col, wname, 0.85f * s, true);
            }
        } else if (g.current_ok && !g.is_preview && finite_f(g.current_screen.x) && finite_f(g.current_screen.y)) {
            const ImVec2 cp = c.map(g.current_screen.x, g.current_screen.y);
            float y = cp.y - 4.0f * s;
            if (cfg.grenade_timer && finite_f(g.remaining_s) && g.remaining_s >= 0.0f) {
                char tbuf[24];
                std::snprintf(tbuf, sizeof tbuf, "%.1f s", g.remaining_s);
                const ImVec2 ts = text_size(c, tbuf, 0.9f * s);
                y -= ts.y;
                draw_text(c, {cp.x, y}, to_u32(cfg.grenade_timer_color), tbuf, 0.9f * s, true);
                y -= 2.0f * s;
            }
            if (cfg.grenade_icon) {
                const ImVec2 ws = text_size(c, wname, 0.95f * s);
                draw_text(c, {cp.x, y - ws.y}, path_col, wname, 0.95f * s, true);
            }
        }
    }
}

}  // namespace esp
