
// ================================================================================
// TG Project: @imguisource_bot
// Main: @ImGui_Source_FIXNEY - ImGui Source
// Additional: @il2cpp_src - shit src 🧨
// ================================================================================

// Dropped weapons and bomb. Behaviour-level restoration of payload 0x2694618 (strings "%d / %u", "%.0f m",
// 3-stop piecewise-linear ammo gradient at 0.25 / 0.50 / 1.00) and 0x2694C70 (strings "Planting", "Explodes", "Defusing", "Lethal", "Safe", "-%d HP"). Read from the payload and kept exactly:
//   bomb scale = clamp(bomb_status_scale, 0.5, 2.0) (non-finite -> 1.0), opacity = bomb_status_opacity / 100, status colour used while
//   more than 7 s remain, otherwise the fixed constant kBombLate, defuse colour while defusing, alpha of the config colour ignored.
// Everything else (layout, ammo thresholds, category bit meaning) is reconstructed from the keys and is marked UNVERIFIED.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "draw_common.h"

namespace esp {

static constexpr ImU32 kBombLate = 0xFF4046FFu;  // payload constant -12564737 = 0xFF4046FF (ABGR), used when <= 7 s are left

void draw_dropped(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.enabled || !cfg.dropped_weapons) return;
    const float scale = std::clamp(cfg.dropped_weapon_scale, 0.5f, 2.0f) * c.ui_scale;
    char buf[96];
    for (const DroppedWeapon& w : c.snap.dropped) {
        if (!w.on_screen || !finite_f(w.distance_m) || w.distance_m < 0.f || w.distance_m > cfg.dropped_weapon_max_distance) continue;
        if (!((uint32_t(cfg.dropped_weapon_categories) >> std::clamp(w.category, 0, 31)) & 1u)) continue;  // UNVERIFIED: category bit mask
        const ImVec2 p = c.map(w.screen.x, w.screen.y);
        ImU32 col = to_u32(cfg.dropped_weapon_color);
        std::snprintf(buf, sizeof buf, "%s", w.name.c_str());
        draw_text(c, p, col, buf, scale, true);
        float y = p.y + text_size(c, buf, scale).y;
        if (w.ammo >= 0 && w.ammo_max > 0) {
            const float r = std::clamp(float(w.ammo) / float(w.ammo_max), 0.0f, 1.0f);
            if (cfg.dropped_weapon_ammo_gradient) {  // Nuar sub_2694618: 3-stop lerp at 0.25 / 0.50 / 1.00
                auto lerp_col = [](const ColorCfg& a, const ColorCfg& b, float t) -> ImU32 {
                    return to_u32(lerp_clamped(a.r, b.r, t), lerp_clamped(a.g, b.g, t),
                                  lerp_clamped(a.b, b.b, t), lerp_clamped(a.a, b.a, t));
                };
                if (r <= 0.25f) {
                    col = lerp_col(cfg.dropped_weapon_ammo_empty_color, cfg.dropped_weapon_ammo_low_color, r * 4.0f);
                } else if (r <= 0.50f) {
                    col = lerp_col(cfg.dropped_weapon_ammo_low_color, cfg.dropped_weapon_ammo_medium_color, (r - 0.25f) * 4.0f);
                } else {
                    col = lerp_col(cfg.dropped_weapon_ammo_medium_color, cfg.dropped_weapon_ammo_full_color, (r - 0.50f) * 2.0f);
                }
            }
            std::snprintf(buf, sizeof buf, "%d / %u", w.ammo, unsigned(w.ammo_max));
            draw_text(c, {p.x, y}, col, buf, scale, true);
            y += text_size(c, buf, scale).y;
        }
        std::snprintf(buf, sizeof buf, "%.0f m", w.distance_m);
        draw_text(c, {p.x, y}, to_u32(cfg.dropped_weapon_color), buf, scale, true);
    }
}

void draw_bomb(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    const BombInfo& b = c.snap.bomb;
    if (!cfg.enabled || !cfg.bomb_status || b.state == BombInfo::None) return;
    float k = cfg.bomb_status_scale;
    k = std::isfinite(k) ? std::clamp(k, 0.5f, 2.0f) : 1.0f;
    const float opacity = std::clamp(cfg.bomb_status_opacity / 100.0f, 0.0f, 1.0f);
    const float scale = k * c.ui_scale;
    ImU32 col = to_u32(cfg.bomb_status_color.r, cfg.bomb_status_color.g, cfg.bomb_status_color.b, 1.0f);
    char buf[96];
    const char* label = "Explodes";
    float t = b.seconds_left;
    if (b.state == BombInfo::Planting) { label = "Planting"; t = -1.0f; }
    else if (b.state == BombInfo::Defusing) {
        label = "Defusing";
        t = b.defuse_left;
        col = to_u32(cfg.bomb_defuse_color.r, cfg.bomb_defuse_color.g, cfg.bomb_defuse_color.b, 1.0f);
    } else if (b.state == BombInfo::Planted && b.seconds_left <= 7.0f) col = kBombLate;
    col = col_mul_alpha(col, opacity);
    const ImVec2 anchor = b.on_screen ? c.map(b.screen.x, b.screen.y) : ImVec2{c.display.x * 0.5f, c.display.y * 0.12f};
    if (finite_f(t) && t >= 0.0f) std::snprintf(buf, sizeof buf, "%s  %.1fs", label, t); else std::snprintf(buf, sizeof buf, "%s", label);
    draw_text(c, anchor, col, buf, scale, true);
    float y = anchor.y + text_size(c, buf, scale).y;
    if (cfg.bomb_damage && finite_f(b.damage_hp) && b.damage_hp >= 0.0f && double(b.damage_hp) <= double(INT32_MAX)) {
        std::snprintf(buf, sizeof buf, "%s  -%d HP", b.lethal ? "Lethal" : "Safe", int(b.damage_hp));
        draw_text(c, {anchor.x, y}, col_mul_alpha(b.lethal ? kBombLate : to_u32(0.4f, 1.0f, 0.4f, 1.0f), opacity), buf, scale, true);
    }
}

void draw_footsteps(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.enabled || !cfg.footsteps) return;
    const float dur = std::isfinite(cfg.footstep_duration) ? std::clamp(cfg.footstep_duration, 0.2f, 6.0f) : 3.0f;
    const float max_dist = std::isfinite(cfg.footstep_max_distance) && cfg.footstep_max_distance > 0.f
        ? cfg.footstep_max_distance : 200.f;
    const uint32_t targets = static_cast<uint32_t>(cfg.footstep_targets);
    const float stroke = 1.6f * c.ui_scale;
    const float outline = stroke + 2.0f * c.ui_scale;
    for (const FootstepEntry& f : c.snap.footsteps) {
        if (!(targets & (f.teammate ? 2u : 1u))) continue;
        if (c.now_ms < f.t_ms) continue;
        const float age_s = float(c.now_ms - f.t_ms) / 1000.0f;
        if (!finite_f(age_s) || age_s > dur) continue;
        if (!finite_f(f.distance_m) || f.distance_m < 0.0f || (max_dist < 200.0f && f.distance_m > max_dist)) continue;

        const float frac = std::clamp(age_s / dur, 0.0f, 1.0f);
        const float alpha = 1.0f - frac;
        const float expand = f.center_ok ? (0.45f + 0.55f * frac) : 1.0f;
        const ColorCfg& cc = f.teammate ? cfg.ally_footstep_color : cfg.enemy_footstep_color;
        const ImU32 col = col_mul_alpha(to_u32(cc), alpha);
        const ImU32 dark = col_mul_alpha(IM_COL32(0, 0, 0, 210), alpha * cc.a);
        auto pt_at = [&](size_t idx, ImVec2& out) -> bool {
            if (!f.ring_ok[idx]) return false;
            float x = f.ring[idx].x, y = f.ring[idx].y;
            if (f.center_ok && finite_f(f.center.x) && finite_f(f.center.y)) {
                x = f.center.x + (x - f.center.x) * expand;
                y = f.center.y + (y - f.center.y) * expand;
            }
            if (!finite_f(x) || !finite_f(y)) return false;
            out = c.map(x, y);
            return true;
        };
        for (size_t i = 0; i < 16; ++i) {
            ImVec2 a{}, b{};
            if (!pt_at(i, a) || !pt_at((i + 1) & 15u, b)) continue;
            c.dl->AddLine(a, b, dark, outline);
            c.dl->AddLine(a, b, col, stroke);
        }
    }
}

void draw_trails(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.trails) return;
    const uint32_t mask = static_cast<uint32_t>(cfg.trail_targets);
    const float max_d = std::isfinite(cfg.trail_max_distance) && cfg.trail_max_distance > 0.f ? cfg.trail_max_distance : 200.f;
    const float base_w = std::clamp(cfg.trail_width * 45.0f, 1.0f, 18.0f) * c.ui_scale;
    const float glow_k = cfg.trail_soft_glow ? std::clamp(cfg.trail_soft_glow_intensity / 100.0f, 0.0f, 1.0f) : 0.0f;
    const float glow_r = std::clamp(cfg.trail_soft_glow_radius, 1.0f, 32.0f) * 0.35f * c.ui_scale;

    for (const TrailProj& tr : c.snap.trails) {
        if (!(mask & tr.target_mask)) continue;
        if (cfg.trail_only_visible && !tr.visible) continue;
        if (max_d < 200.f && finite_f(tr.distance_m) && tr.distance_m > max_d) continue;
        if (tr.pts.size() < 2) continue;
        const ColorCfg& cc = (tr.target_mask & 1u) ? cfg.trail_own_color
                           : (tr.target_mask & 4u) ? cfg.trail_ally_color : cfg.trail_enemy_color;
        const size_t n = tr.pts.size();
        for (size_t i = 0; i < n; ++i) {
            const auto& pt = tr.pts[i];
            if (!pt.ok || !finite_f(pt.screen.x) || !finite_f(pt.screen.y)) continue;
            const float u = float(i + 1) / float(n);
            const float taper = cfg.trail_taper ? (0.15f + 0.85f * u) : 1.0f;
            const ImVec2 p0 = c.map(pt.screen.x, pt.screen.y);
            const ImU32 col = col_mul_alpha(to_u32(cc), pt.alpha * taper);
            if (cfg.trail_style == 2) {   // dots
                c.dl->AddCircleFilled(p0, std::max(base_w * 0.45f * taper, 1.2f), col, 8);
                continue;
            }
            if (i == 0 || !tr.pts[i - 1].ok) continue;
            const ImVec2 pprev = c.map(tr.pts[i - 1].screen.x, tr.pts[i - 1].screen.y);
            const float w = std::max((cfg.trail_style == 0 ? base_w * 1.4f : base_w * 0.7f) * taper, 1.0f);
            if (glow_k > 0.0f) c.dl->AddLine(pprev, p0, col_mul_alpha(col, glow_k * 0.25f), w + glow_r);
            c.dl->AddLine(pprev, p0, col, w);
        }
    }
}

void draw_jump_circles(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.jump_circles) return;
    const float op = std::clamp(cfg.jump_circle_opacity, 0.0f, 1.0f);
    const float w = std::clamp(cfg.jump_circle_width * 55.0f, 1.0f, 12.0f) * c.ui_scale;
    const ColorCfg& cc = cfg.jump_circle_color;
    for (const JumpCircleProj& jc : c.snap.jump_circles) {
        if (!jc.ok || jc.alpha <= 0.0f) continue;
        const ImU32 col = col_mul_alpha(to_u32(cc), jc.alpha * op);
        const ImU32 glow = col_mul_alpha(col, 0.28f);
        for (size_t i = 0; i < 24; ++i) {
            const size_t j = (i + 1) % 24;
            if (!jc.ring_ok[i] || !jc.ring_ok[j]) continue;
            const ImVec2 a = c.map(jc.ring[i].x, jc.ring[i].y), b = c.map(jc.ring[j].x, jc.ring[j].y);
            if (!finite_f(a.x) || !finite_f(a.y) || !finite_f(b.x) || !finite_f(b.y)) continue;
            c.dl->AddLine(a, b, glow, w + 3.0f * c.ui_scale);
            c.dl->AddLine(a, b, col, w);
        }
    }
}

void draw_ghosts(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.backtrack && !cfg.afterimage) return;
    for (const GhostSkeleton& g : c.snap.ghosts) {
        if (g.segs.empty() || c.now_ms < g.t_ms) continue;
        if (g.kind == 0) {
            if (!cfg.backtrack) continue;
            const uint32_t mask = static_cast<uint32_t>(cfg.backtrack_targets);
            if (!(mask & (g.teammate ? 2u : 1u))) continue;
            if (!cfg.backtrack_through_walls && !g.visible) continue;
        } else {
            if (!cfg.afterimage) continue;
            if (cfg.afterimage_event == 1 && !g.is_kill) continue;
        }
        const float dur = g.kind == 0
            ? (cfg.backtrack_duration > 0.0f ? cfg.backtrack_duration : 0.75f)
            : (cfg.afterimage_duration > 0.0f ? cfg.afterimage_duration : 1.0f);
        const float age = float(c.now_ms - g.t_ms) * 0.001f;
        if (!finite_f(age) || age > dur) continue;
        const float fade = (g.kind == 1 && cfg.afterimage_disappearance == 1)
            ? 1.0f : (1.0f - std::clamp(age / dur, 0.0f, 1.0f));
        const ColorCfg& cc = g.kind == 0 ? cfg.backtrack_color : cfg.afterimage_color;
        const ImU32 col = col_mul_alpha(to_u32(cc), fade);
        const float th = std::clamp(g.kind == 0 ? cfg.backtrack_skeleton_thickness : cfg.afterimage_thickness, 0.5f, 4.0f) * c.ui_scale;
        const bool glow_on = g.kind == 0 ? (cfg.backtrack_appearance_soft_glow != 0) : (cfg.afterimage_appearance_soft_glow != 0);
        const float glow_r = std::clamp(g.kind == 0 ? cfg.backtrack_appearance_soft_glow_radius : cfg.afterimage_appearance_soft_glow_radius, 1.0f, 32.0f) * 0.3f * c.ui_scale;
        for (const auto& edge : g.segs) {
            const ImVec2 a = c.map(edge.a.x, edge.a.y), b = c.map(edge.b.x, edge.b.y);
            if (!finite_f(a.x) || !finite_f(a.y) || !finite_f(b.x) || !finite_f(b.y)) continue;
            if (glow_on) c.dl->AddLine(a, b, col_mul_alpha(col, 0.25f), th + glow_r);
            c.dl->AddLine(a, b, col, th);
        }
    }
}

void draw_hit_particles(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.particles || c.snap.hits.empty()) return;
    const float dur = std::clamp(finite_f(cfg.particles_duration) ? cfg.particles_duration : 1.0f, 0.1f, 3.0f);
    const int count = std::clamp(cfg.particles_amount, 4, 200);
    const int per_hit = std::min(count, 48);
    const ColorCfg& cc = cfg.particles_color;

    for (const HitEntry& h : c.snap.hits) {
        if (!h.on_screen || c.now_ms < h.t_ms) continue;
        if (cfg.particles_event == 1 && h.hp_after != 0) continue;
        const float age = float(c.now_ms - h.t_ms) * 0.001f;
        if (!finite_f(age) || age < 0.0f || age >= dur) continue;
        const float t = age / dur;
        const float alpha = 1.0f - t;
        const ImVec2 origin = c.map(h.screen.x, h.screen.y);
        const ImU32 col = col_mul_alpha(to_u32(cc), alpha);
        uint32_t seed = uint32_t(h.t_ms ^ (uint64_t(h.damage) * 2654435761u)) | 1u;
        auto rnd = [&]() -> float {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            return float(seed & 0xFFFFu) / 65536.0f;
        };
        for (int i = 0; i < per_hit; ++i) {
            const float ang = rnd() * 6.2831853f;
            const float spd = (35.0f + rnd() * 145.0f) * c.ui_scale;
            const float grav = (cfg.particles_style == 2 ? 240.0f : cfg.particles_style == 0 ? 90.0f : -25.0f) * c.ui_scale;
            const float px = origin.x + std::cos(ang) * spd * age;
            const float py = origin.y + std::sin(ang) * spd * age + 0.5f * grav * age * age;
            if (cfg.particles_style == 0) { // sparks: directional streak
                const float px2 = origin.x + std::cos(ang) * spd * std::max(0.0f, age - 0.045f);
                const float py2 = origin.y + std::sin(ang) * spd * std::max(0.0f, age - 0.045f) + 0.5f * grav * age * age;
                c.dl->AddLine({px, py}, {px2, py2}, col, std::max(1.5f * c.ui_scale, 1.0f));
            } else if (cfg.particles_style == 1) { // smoke puffs
                const float r = (3.5f + 12.0f * t) * c.ui_scale;
                c.dl->AddCircleFilled({px, py}, r, col_mul_alpha(col, 0.35f), 10);
            } else { // blood drops
                const float r = std::max((2.8f - 1.5f * t) * c.ui_scale, 1.0f);
                c.dl->AddCircleFilled({px, py}, r, col, 8);
            }
        }
    }
}

}  // namespace esp
