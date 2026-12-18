
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

// Per-player ESP.
//
// Provenance of each part (details in docs/STATUS.md):
//   * geometry inputs (rect, feet, head, 3D box)      - exact, produced by core/projection.cpp (payload 0x26FFC24 / 0x26FF3E4);
//   * corner-bracket proportions 0.28 w / 0.35 h       - constants read in payload 0x268D4C8;
//   * box_style == 4 means "3D box" and needs box3d_ok - read in payload 0x2685D60;
//   * everything else (which style value is which 2D shape, bar sides, label placement, fade direction, arrow geometry)
//     is a behaviour-level reconstruction from the configuration keys and the label strings ("%u HP", "%u AP", "%u$",
//     "%.0f m", "%u ms", "%u / %u"); it is NOT a line-by-line port and the unverified choices are marked UNVERIFIED.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

#include "draw_common.h"
#include "../game/weapon_names.h"

namespace esp {

static const char* weapon_label(uint8_t id) { return game::weapon_name(id); }

struct SmoothBarEntry {
    float val = 1.0f;
    uint64_t t_ms = 0;
};

// Nuar sub_268B378 exponential bar smoothing: cur += (target - cur) * (1 - exp(-18 * dt)).
static float smooth_bar_value(uint64_t key, float target, uint64_t now_ms) {
    static std::unordered_map<uint64_t, SmoothBarEntry> cache;
    if (cache.size() > 256) {
        for (auto it = cache.begin(); it != cache.end();)
            it = (now_ms > it->second.t_ms && now_ms - it->second.t_ms > 2000) ? cache.erase(it) : std::next(it);
    }
    auto it = cache.find(key);
    if (it == cache.end() || now_ms < it->second.t_ms || float(now_ms - it->second.t_ms) * 0.001f > 0.5f) {
        cache[key] = {target, now_ms};
        return target;
    }
    const float dt = std::max(float(now_ms - it->second.t_ms) * 0.001f, 0.0f);
    it->second.t_ms = now_ms;
    float cur = it->second.val;
    if (dt > 0.0f && std::fabs(target - cur) > 0.004f) {
        cur = cur + (target - cur) * (1.0f - std::exp(-18.0f * dt));
        it->second.val = cur;
        return cur;
    }
    if (std::fabs(target - cur) <= 0.004f) {
        it->second.val = target;
        return target;
    }
    return cur;
}

static void glow_line(const DrawCtx& c, ImVec2 a, ImVec2 b, ImU32 col, float th) {
    if (!c.cfg.esp_soft_glow) return;
    const float k = std::clamp(c.cfg.esp_soft_glow_intensity / 100.0f, 0.0f, 1.0f);
    const float r = std::clamp(c.cfg.esp_soft_glow_radius, 1.0f, 32.0f) * 0.35f * c.ui_scale;
    if (k <= 0.0f || r <= 0.0f) return;
    c.dl->AddLine(a, b, col_mul_alpha(col, k * 0.16f), th + r * 2.0f);
    c.dl->AddLine(a, b, col_mul_alpha(col, k * 0.28f), th + r);
}

static void glow_rect(const DrawCtx& c, ImVec2 mn, ImVec2 mx, ImU32 col, float rounding, float th) {
    if (!c.cfg.esp_soft_glow) return;
    const float k = std::clamp(c.cfg.esp_soft_glow_intensity / 100.0f, 0.0f, 1.0f);
    const float r = std::clamp(c.cfg.esp_soft_glow_radius, 1.0f, 32.0f) * 0.35f * c.ui_scale;
    if (k <= 0.0f || r <= 0.0f) return;
    c.dl->AddRect(mn, mx, col_mul_alpha(col, k * 0.16f), rounding, 0, th + r * 2.0f);
    c.dl->AddRect(mn, mx, col_mul_alpha(col, k * 0.28f), rounding, 0, th + r);
}

ImVec2 text_size(const DrawCtx&, const char* text, float scale) {
    if (!text || !finite_f(scale) || scale <= 0.f) return {};
    ImFont* f = ImGui::GetFont();
    const float size = ImGui::GetFontSize() * std::max(scale, 0.1f);
    return f->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
}

void draw_text(const DrawCtx& c, ImVec2 pos, ImU32 col, const char* text, float scale, bool centered_x) {
    if (!text || !finite_f(pos.x) || !finite_f(pos.y) || !finite_f(scale) || scale <= 0.f) return;
    ImFont* f = ImGui::GetFont();
    const float size = ImGui::GetFontSize() * std::max(scale, 0.1f);
    if (centered_x) pos.x -= f->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x * 0.5f;
    if (c.cfg.text_outline) {
        const ImU32 o = col_mul_alpha(0xFF000000u, alpha01(col));
        for (const ImVec2 d : {ImVec2{-1, 0}, ImVec2{1, 0}, ImVec2{0, -1}, ImVec2{0, 1}})
            c.dl->AddText(f, size, {pos.x + d.x, pos.y + d.y}, o, text);
    }
    c.dl->AddText(f, size, pos, col, text);
}

// Nuar sub_268E65C rounded status pill badge: rounding = max(h * 0.18, 2.0).
static void draw_status_pill(const DrawCtx& c, ImVec2 pos, ImU32 col, const char* text, float scale, float fade, bool centered_x) {
    const ImVec2 sz = text_size(c, text, scale);
    const float pad_x = std::max(4.0f * c.ui_scale, 2.0f);
    const float pad_y = std::max(1.5f * c.ui_scale, 1.0f);
    const float x = centered_x ? pos.x - sz.x * 0.5f : pos.x;
    const ImVec2 tl{x - pad_x, pos.y - pad_y}, br{x + sz.x + pad_x, pos.y + sz.y + pad_y};
    const float rad = std::max((br.y - tl.y) * 0.18f, 2.0f);
    c.dl->AddRectFilled(tl, br, IM_COL32(10, 12, 16, int(170.0f * fade)), rad);
    c.dl->AddRect(tl, br, col_mul_alpha(col, 0.5f), rad, 0, 1.0f);
    draw_text(c, {x, pos.y}, col, text, scale, false);
}

// Stylized Nuar sub_268DC44 avatar emblem (using cached team tint, scale 0.5..2.0, rounding 0..100%, and name initials).
static void draw_avatar_badge(const DrawCtx& c, ImVec2 tl, float size, const PlayerEsp& p, float fade) {
    const VisualsConfig& cfg = c.cfg;
    const float rnd = std::clamp(cfg.avatar_rounding, 0.0f, 100.0f) * 0.01f * (size * 0.5f);
    const ColorCfg& at = cfg.avatar_tint;
    const ColorCfg base = p.teammate ? cfg.ally_color : (p.visible ? cfg.enemy_box_visible_color : cfg.enemy_box_hidden_color);
    const ImU32 bg = to_u32(0.14f * at.r + 0.18f * base.r, 0.16f * at.g + 0.18f * base.g, 0.22f * at.b + 0.18f * base.b, 0.92f * at.a * fade);
    const ImU32 rim = to_u32(base.r * at.r, base.g * at.g, base.b * at.b, 0.85f * at.a * fade);
    const ImVec2 br{tl.x + size, tl.y + size};
    glow_rect(c, tl, br, rim, rnd, 1.5f);
    c.dl->AddRectFilled(tl, br, bg, rnd);
    c.dl->AddRect(tl, br, rim, rnd, 0, std::max(1.0f * c.ui_scale, 1.0f));
    char mono[3] = {'?', '\0', '\0'};
    if (!p.name.empty()) {
        mono[0] = (p.name[0] >= 'a' && p.name[0] <= 'z') ? char(p.name[0] - 32) : p.name[0];
        if (p.name.size() > 1 && static_cast<unsigned char>(p.name[1]) < 128 && p.name[1] != ' ')
            mono[1] = (p.name[1] >= 'a' && p.name[1] <= 'z') ? char(p.name[1] - 32) : p.name[1];
    }
    const float sc = std::max(size / std::max(ImGui::GetFontSize(), 8.0f) * 0.56f, 0.35f);
    const ImVec2 msz = text_size(c, mono, sc);
    draw_text(c, {tl.x + (size - msz.x) * 0.5f, tl.y + (size - msz.y) * 0.5f}, to_u32(at.r, at.g, at.b, fade), mono, sc, false);
}

static void box_corners(const DrawCtx& c, ImVec2 mn, ImVec2 mx, ImU32 col, float th, bool glow) {
    const float w = mx.x - mn.x, h = mx.y - mn.y, lx = w * 0.28f, ly = h * 0.35f;  // 0x268D4C8
    const ImVec2 pts[4] = {mn, {mx.x, mn.y}, mx, {mn.x, mx.y}};
    const float dx[4] = {lx, -lx, -lx, lx}, dy[4] = {ly, ly, -ly, -ly};
    for (int i = 0; i < 4; ++i) {
        const ImVec2 h1{pts[i].x + dx[i], pts[i].y}, h2{pts[i].x, pts[i].y + dy[i]};
        if (glow) { glow_line(c, pts[i], h1, col, th); glow_line(c, pts[i], h2, col, th); }
        c.dl->AddLine(pts[i], h1, col, th);
        c.dl->AddLine(pts[i], h2, col, th);
    }
}

static bool box_3d_valid(const DrawCtx& c, const Box3dCorners& b) {
    ImVec2 lo{FLT_MAX, FLT_MAX}, hi{-FLT_MAX, -FLT_MAX};
    for (const auto& p : b.p) {
        const auto v = c.map(p.x, p.y);
        if (!finite_f(v.x) || !finite_f(v.y)) return false;
        lo.x = std::min(lo.x, v.x); lo.y = std::min(lo.y, v.y);
        hi.x = std::max(hi.x, v.x); hi.y = std::max(hi.y, v.y);
    }
    return finite_f(hi.x - lo.x) && finite_f(hi.y - lo.y) && hi.x - lo.x > 1.f && hi.y - lo.y > 1.f;
}
static void box_3d(const DrawCtx& c, const Box3dCorners& b, ImU32 col, float th, bool glow) {
    static const int e[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& k : e) {
        const ImVec2 a = c.map(b.p[k[0]].x, b.p[k[0]].y), d = c.map(b.p[k[1]].x, b.p[k[1]].y);
        if (glow) glow_line(c, a, d, col, th);
        c.dl->AddLine(a, d, col, th);
    }
}

static ImU32 col_a(const ColorCfg& cc, float fade) { return to_u32(cc.r, cc.g, cc.b, cc.a * fade); }

// Independent layout: 0 left, 1 right, 2 bottom, 3 top.
static void value_bar(const DrawCtx& c, ImVec2 mn, ImVec2 mx, int side, int slot, float ratio, ImU32 fill, ImU32 back, bool outline, const char* number, ImU32 number_color) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    const float th = std::max(3.0f, (mx.x - mn.x) * 0.07f), gap = 3.0f + float(slot) * (th + 2.0f);
    ImVec2 a, b;
    if (side == 0) { a = {mn.x - gap - th, mn.y}; b = {mn.x - gap, mx.y}; }
    else if (side == 1) { a = {mx.x + gap, mn.y}; b = {mx.x + gap + th, mx.y}; }
    else if (side == 3) { a = {mn.x, mn.y - gap - th}; b = {mx.x, mn.y - gap}; }
    else { a = {mn.x, mx.y + gap}; b = {mx.x, mx.y + gap + th}; }
    if (outline) c.dl->AddRectFilled({a.x - 1, a.y - 1}, {b.x + 1, b.y + 1}, col_mul_alpha(0xFF000000u, alpha01(back)));
    c.dl->AddRectFilled(a, b, back);
    if (side >= 2) c.dl->AddRectFilled(a, {a.x + (b.x - a.x) * ratio, b.y}, fill);
    else c.dl->AddRectFilled({a.x, b.y - (b.y - a.y) * ratio}, b, fill);
    if (number) {
        const float scale = c.cfg.text_scale * c.ui_scale;
        const auto sz = text_size(c, number, scale);
        const ImVec2 pos = side >= 2 ? ImVec2{a.x + (b.x - a.x) * ratio - sz.x * 0.5f, (a.y + b.y - sz.y) * 0.5f}
                                     : ImVec2{(a.x + b.x - sz.x) * 0.5f, b.y - (b.y - a.y) * ratio - sz.y * 0.5f};
        draw_text(c, pos, number_color, number, scale, false);
    }
}

static void arrow_offscreen(const DrawCtx& c, const PlayerEsp& p, ImU32 col) {
    const float W = c.display.x, H = c.display.y;
    const ImVec2 mid{W * 0.5f, H * 0.5f};
    if (!p.screen.head_ok && !p.screen.feet_ok) return;
    const Vec3& s = p.screen.head_ok ? p.screen.head : p.screen.feet;
    if (!finite_f(s.x) || !finite_f(s.y) || !finite_f(s.z)) return;
    ImVec2 d{s.x * c.sx - mid.x, s.y * c.sy - mid.y};
    if (s.z <= 0.0f) { d.x = -d.x; d.y = -d.y; }
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (!std::isfinite(len) || !(len > 1e-3f) || W <= 80.f || H <= 80.f) return;
    d.x /= len; d.y /= len;
    const float rx = W * 0.5f - 40.0f, ry = H * 0.5f - 40.0f;
    const float k = 1.0f / std::sqrt((d.x * d.x) / (rx * rx) + (d.y * d.y) / (ry * ry));
    const ImVec2 tip{mid.x + d.x * k, mid.y + d.y * k};
    const float sz = 14.0f * std::clamp(c.cfg.offscreen_arrow_size, 0.5f, 2.0f) * c.ui_scale;
    const ImVec2 n{-d.y, d.x};
    const ImVec2 a{tip.x - d.x * sz + n.x * sz * 0.55f, tip.y - d.y * sz + n.y * sz * 0.55f}, b{tip.x - d.x * sz - n.x * sz * 0.55f, tip.y - d.y * sz - n.y * sz * 0.55f};
    c.dl->AddTriangleFilled(tip, a, b, col);
    c.dl->AddTriangle(tip, a, b, col_mul_alpha(0xFF000000u, alpha01(col)), 1.0f);
}

static void snapline(const DrawCtx& c, const PlayerEsp& p, ImVec2 mn, ImVec2 mx, ImU32 col) {
    const VisualsConfig& cfg = c.cfg;
    const float W = c.display.x, H = c.display.y;
    const ImVec2 from = cfg.snapline_origin == 1 ? ImVec2{W * 0.5f, H * 0.5f} : cfg.snapline_origin == 2 ? ImVec2{W * 0.5f, 0.0f} : ImVec2{W * 0.5f, H};
    const float cx = (mn.x + mx.x) * 0.5f;
    const ImVec2 to = cfg.snapline_target == 1 ? ImVec2{cx, (mn.y + mx.y) * 0.5f} : cfg.snapline_target == 2 ? ImVec2{cx, mn.y} : ImVec2{cx, mx.y};
    (void)p;
    const float th = std::max(cfg.snapline_thickness, 0.5f) * c.ui_scale;
    glow_line(c, from, to, col, th);
    c.dl->AddLine(from, to, col, th);
}

static void draw_player_hitboxes(const DrawCtx& c, const PlayerEsp& p, float fade) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.hitboxes || p.hitboxes.empty() || !finite_f(cfg.hitbox_thickness)) return;
    const bool vis = p.visible;
    const uint32_t target_bit = p.is_local ? 4u : (p.teammate ? 2u : 1u);
    const bool target_ok = (cfg.hitbox_targets == 0) ? (!p.is_local && !p.teammate) : ((cfg.hitbox_targets & target_bit) != 0);
    const bool vis_ok = p.is_local || !cfg.hitbox_only_visible || vis;
    const bool dist_ok = p.is_local || cfg.hitbox_max_distance <= 0.f || !finite_f(p.distance_m) || p.distance_m <= cfg.hitbox_max_distance;
    if (!target_ok || !vis_ok || !dist_ok) return;
    const float th = std::clamp(cfg.hitbox_thickness, 1.f, 4.f) * c.ui_scale;
    const ColorCfg& hcc = p.is_local
        ? (vis ? cfg.hitbox_own_visible_color : cfg.hitbox_own_occluded_color)
        : (p.teammate ? (vis ? cfg.hitbox_ally_visible_color : cfg.hitbox_ally_occluded_color)
                      : (vis ? cfg.hitbox_enemy_visible_color : cfg.hitbox_enemy_occluded_color));
    const ImU32 hb_col = col_a(hcc, fade);
    const ImU32 hb_fill = col_mul_alpha(hb_col, 0.30f);
    for (const auto& hb : p.hitboxes) {
        if (cfg.hitbox_parts == 1 && hb.group != 0) continue;
        if (cfg.hitbox_parts == 2 && hb.group != 1) continue;
        Box3dCorners b3{};
        for (int i = 0; i < 8; ++i) b3.p[i] = hb.p[i];
        if (!box_3d_valid(c, b3)) continue;
        if (cfg.hitbox_style == 1) {
            c.dl->AddQuadFilled(c.map(b3.p[0].x, b3.p[0].y), c.map(b3.p[1].x, b3.p[1].y),
                                c.map(b3.p[2].x, b3.p[2].y), c.map(b3.p[3].x, b3.p[3].y), hb_fill);
            c.dl->AddQuadFilled(c.map(b3.p[4].x, b3.p[4].y), c.map(b3.p[5].x, b3.p[5].y),
                                c.map(b3.p[6].x, b3.p[6].y), c.map(b3.p[7].x, b3.p[7].y), hb_fill);
        }
        box_3d(c, b3, hb_col, th, cfg.esp_soft_glow != 0);
    }
}

int draw_players(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.enabled) return 0;
    int drawn = 0;
    for (const PlayerEsp& p : c.snap.players) {
        const int first_vertex = c.dl->VtxBuffer.Size;
        struct CountOutput {
            ImDrawList* dl; int first; int& count;
            ~CountOutput() { if (dl->VtxBuffer.Size > first) ++count; }
        } count_output{c.dl, first_vertex, drawn};
        if (p.is_local) {
            if (p.alive) draw_player_hitboxes(c, p, 1.0f);
            continue;
        }
        float death_fade = 1.0f;
        if (!p.alive) {
            if (!cfg.death_fade || !finite_f(p.death_age_s) || p.death_age_s < 0.0f || !finite_f(cfg.death_fade_duration) || cfg.death_fade_duration <= 0.0f || p.death_age_s >= cfg.death_fade_duration) continue;
            death_fade = 1.0f - p.death_age_s / cfg.death_fade_duration;
        }
        if (p.teammate && !cfg.include_teammates) continue;
        if (cfg.only_visible && !p.visible) continue;
        float fade = death_fade;
        if (cfg.distance_fade && finite_f(p.distance_m) && p.distance_m >= 0.f && finite_f(cfg.distance_fade_start) && finite_f(cfg.distance_fade_end) && cfg.distance_fade_end > cfg.distance_fade_start && !(cfg.distance_fade_ignore_visible && p.visible)) {
            const float t = (p.distance_m - cfg.distance_fade_start) / std::max(cfg.distance_fade_end - cfg.distance_fade_start, 1.0f);
            fade *= 1.0f - std::clamp(t, 0.0f, 1.0f);
            if (fade <= 0.0f) continue;
        }
        const PlayerScreen& s = p.screen;
        const bool vis = p.visible;
        const ColorCfg& box_cc = p.teammate ? cfg.ally_color : vis ? cfg.enemy_box_visible_color : cfg.enemy_box_hidden_color;
        const ImU32 col = col_a(box_cc, fade);

        if (!s.rect_visible) {
            if (cfg.offscreen_arrows) arrow_offscreen(c, p, col_a(vis ? cfg.enemy_arrow_visible_color : cfg.enemy_arrow_hidden_color, fade));
            continue;
        }
        const float pad = cfg.box_padding;
        const ImVec2 mn = c.map(s.rect_left - pad, s.rect_top - pad), mx = c.map(s.rect_right + pad, s.rect_bottom + pad);
        const float th = std::max(cfg.box_thickness, 0.5f) * c.ui_scale, rounding = cfg.box_rounding;
        const float bw = mx.x - mn.x, bh = mx.y - mn.y;
        if (!finite_f(mn.x) || !finite_f(mn.y) || !finite_f(mx.x) || !finite_f(mx.y) || !finite_f(bw) || !finite_f(bh) || !(bw > 1.0f) || !(bh > 1.0f)) continue;

        if (cfg.snaplines) snapline(c, p, mn, mx, col_a(vis ? cfg.enemy_snapline_visible_color : cfg.enemy_snapline_hidden_color, fade));

        if (cfg.box) {
            const bool is3d = cfg.box_style == 4 && s.box3d_ok && box_3d_valid(c, s.box3d);
            if (cfg.box_fill && !is3d) c.dl->AddRectFilled(mn, mx, col_a(cfg.box_fill_color, fade), rounding);
            const ImU32 shadow = col_mul_alpha(0xFF000000u, fade * 0.85f);
            if (is3d) {
                if (cfg.outline) box_3d(c, s.box3d, shadow, th + 2.0f, false);
                box_3d(c, s.box3d, col, th, cfg.esp_soft_glow != 0);
            } else if (cfg.box_style == 1 || cfg.box_style == 3) {
                if (cfg.outline) box_corners(c, {mn.x - 1, mn.y - 1}, {mx.x + 1, mx.y + 1}, shadow, th + 2.0f, false);
                box_corners(c, mn, mx, col, th, cfg.esp_soft_glow != 0);
            } else {
                glow_rect(c, mn, mx, col, rounding, th);
                if (cfg.outline) c.dl->AddRect({mn.x - 1, mn.y - 1}, {mx.x + 1, mx.y + 1}, shadow, rounding, 0, th + 2.0f);
                c.dl->AddRect(mn, mx, col, rounding, 0, th);
            }
        }

        if (cfg.skeleton && (cfg.skeleton_parts == 0 || cfg.skeleton_parts == 1) && !p.preview_pose.empty() && finite_f(cfg.skeleton_thickness)) {
            const float thickness = std::clamp(cfg.skeleton_thickness, 1.f, 4.f) * c.ui_scale;
            const ImU32 pose_color = col_a(p.teammate ? cfg.ally_color : vis ? cfg.enemy_skeleton_visible_color : cfg.enemy_skeleton_hidden_color, fade);
            for (const auto& edge : p.preview_pose) {
                if (edge.head_part != (cfg.skeleton_parts == 1)) continue;
                const ImVec2 a = c.map(edge.a.x, edge.a.y), b = c.map(edge.b.x, edge.b.y);
                if (!finite_f(a.x) || !finite_f(a.y) || !finite_f(b.x) || !finite_f(b.y) || (a.x == b.x && a.y == b.y)) continue;
                glow_line(c, a, b, pose_color, thickness);
                if (cfg.outline) c.dl->AddLine(a, b, col_mul_alpha(0xFF000000u, fade * 0.85f), thickness + 2.f);
                c.dl->AddLine(a, b, pose_color, thickness);
                if (cfg.skeleton_joints) {
                    c.dl->AddCircleFilled(a, thickness, pose_color);
                    c.dl->AddCircleFilled(b, thickness, pose_color);
                }
            }
        }

        draw_player_hitboxes(c, p, fade);

        if (s.head_ok && cfg.head_dot_size > 0.0f && finite_f(s.head.x) && finite_f(s.head.y)) {
            const ColorCfg& hc = p.teammate ? cfg.ally_color : vis ? cfg.enemy_head_dot_visible_color : cfg.enemy_head_dot_hidden_color;
            // Nuar sub_2685D60: head_dot_style == 0 scales with box height, != 0 uses fixed pixel radius * ui_scale.
            const float r = cfg.head_dot_style != 0
                ? std::max(cfg.head_dot_size * c.ui_scale, 1.5f)
                : std::max(std::clamp(cfg.head_dot_size / 5.0f, 0.3f, 2.4f) * (bh * 0.08f), 1.5f);
            const ImVec2 hp = c.map(s.head.x, s.head.y);
            if (finite_f(hp.x) && finite_f(hp.y) && finite_f(r)) {
                const ImU32 hd = col_a(hc, fade);
                if (cfg.esp_soft_glow) c.dl->AddCircleFilled(hp, r + std::clamp(cfg.esp_soft_glow_radius * 0.35f, 1.0f, 8.0f), col_mul_alpha(hd, 0.3f));
                c.dl->AddCircleFilled(hp, r, hd);
                if (cfg.outline) c.dl->AddCircle(hp, r, col_mul_alpha(0xFF000000u, fade * 0.85f), 0, 1.0f);
            }
        }

        if (p.has_vitals) {
            char number[24];
            if (cfg.health_bar && p.hp >= 0) {
                const float raw_r = std::clamp(float(p.hp) / 100.0f, 0.0f, 1.0f);
                const float r = p.id ? smooth_bar_value((p.id << 1) | 0u, raw_r, c.now_ms) : raw_r;
                const auto& lo = cfg.low_health_color; const auto& hi = cfg.full_health_color;
                const ImU32 fill = to_u32(lerp_clamped(lo.r, hi.r, r), lerp_clamped(lo.g, hi.g, r), lerp_clamped(lo.b, hi.b, r), lerp_clamped(lo.a, hi.a, r) * fade);
                std::snprintf(number, sizeof number, "%d", p.hp);
                value_bar(c, mn, mx, std::clamp(cfg.health_bar_position, 0, 3), 0, r, fill, col_mul_alpha(0xFF202020u, fade * 0.7f), cfg.outline, cfg.health_bar_text ? number : nullptr, col_a(cfg.health_bar_text_color, fade));
            }
            if (cfg.armor_bar && p.armor > 0) {
                const float raw_r = std::clamp(float(p.armor) / 100.0f, 0.0f, 1.0f);
                const float r = p.id ? smooth_bar_value((p.id << 1) | 1u, raw_r, c.now_ms) : raw_r;
                const int side = std::clamp(cfg.armor_bar_position, 0, 3);
                const int slot = (cfg.health_bar && p.hp >= 0 && std::clamp(cfg.health_bar_position, 0, 3) == side) ? 1 : 0;
                std::snprintf(number, sizeof number, "%d", p.armor);
                value_bar(c, mn, mx, side, slot, r, col_a(cfg.armor_bar_color, fade), col_mul_alpha(0xFF202020u, fade * 0.7f), cfg.outline, cfg.armor_bar_text ? number : nullptr, col_a(cfg.armor_bar_text_color, fade));
            }
        }

        // ---- text labels & badges ----------------------------------------------------------------------------------------------------------
        const float ts = std::max(cfg.text_scale, 0.1f) * c.ui_scale;
        struct Line { char text[112]; ImU32 col; bool pill = false; bool has_avatar = false; };
        std::vector<Line> stack[5];   // index = side 1..4
        auto add = [&](uint8_t placement, int auto_side, const char* t, ImU32 cl, bool pill = false, bool has_av = false) {
            Line l; std::snprintf(l.text, sizeof l.text, "%s", t); l.col = cl; l.pill = pill; l.has_avatar = has_av;
            stack[placement >= 1 && placement <= 4 ? placement : auto_side].push_back(l);
        };
        char buf[112];
        const auto& pl = cfg;
        if (p.has_vitals && cfg.health_text && p.hp >= 0) { std::snprintf(buf, sizeof buf, "%d HP", p.hp); add(pl.player_esp_placements_health_text, 2, buf, col_a(cfg.health_text_color, fade)); }
        if (p.has_vitals && cfg.armor_text && p.armor > 0) { std::snprintf(buf, sizeof buf, "%d AP", p.armor); add(pl.player_esp_placements_armor_text, 2, buf, col_a(cfg.armor_text_color, fade)); }
        if (cfg.weapon && p.has_weapon && !p.weapon.empty()) {
            const bool ammo_ok = p.ammo >= 0 && p.ammo_max > 0;
            if (cfg.weapon_display == 2) { if (ammo_ok) { std::snprintf(buf, sizeof buf, "%d / %d", p.ammo, p.ammo_max); add(pl.player_esp_placements_weapon_ammo, 2, buf, col_a(cfg.weapon_color, fade)); } }
            else {
                if (cfg.weapon_display == 1 && ammo_ok) std::snprintf(buf, sizeof buf, "%s  %d / %d", p.weapon.c_str(), p.ammo, p.ammo_max);
                else std::snprintf(buf, sizeof buf, "%s", p.weapon.c_str());
                add(pl.player_esp_placements_weapon_ammo, 2, buf, col_a(cfg.weapon_color, fade));
            }
        }
        const bool tele_dist = cfg.distance && finite_f(p.distance_m) && p.distance_m >= 0, tele_ping = cfg.ping && p.ping_ms >= 0;
        if (tele_dist) { std::snprintf(buf, sizeof buf, "%.0f m", p.distance_m); add(pl.player_esp_placements_telemetry, 2, buf, col_a(cfg.distance_color, fade)); }
        if (tele_ping) { std::snprintf(buf, sizeof buf, "%d ms", p.ping_ms); add(pl.player_esp_placements_telemetry, 2, buf, col_a(cfg.ping_color, fade)); }
        if (cfg.money && p.money >= 0) { std::snprintf(buf, sizeof buf, "%d$", p.money); add(pl.player_esp_placements_money, 2, buf, col_a(cfg.money_color, fade)); }
        if (cfg.loadout && !p.items.empty()) {
            std::string line;
            auto grenade = [](uint8_t id) { return id >= 91 && id <= 95; };
            for (uint8_t id : p.items) {
                const char* n = weapon_label(id);
                if (!n || id == 100 || id == 70 || (id >= 71 && id <= 88) || id == 123) continue;
                const bool g = grenade(id);
                if ((g && cfg.loadout_display == 1) || (!g && cfg.loadout_display == 2)) continue;
                if (!g && p.has_weapon && p.weapon == n) continue;
                if (!line.empty()) line += ", ";
                line += n;
            }
            if (!line.empty()) add(pl.player_esp_placements_loadout, 2, line.c_str(), col_a(cfg.loadout_color, fade));
        }
        if (cfg.bomb && p.has_bomb) add(pl.player_esp_placements_bomb, 1, "BOMB", col_a(cfg.bomb_color, fade), true);
        if (cfg.armor_indicator && p.helmet) add(pl.player_esp_placements_status_indicators, 4, "ARMOR", col_a(cfg.armor_indicator_color, fade), true);
        if (cfg.scope_indicator && p.scoped) add(pl.player_esp_placements_status_indicators, 4, "SCOPE", col_a(cfg.scope_indicator_color, fade), true);
        if (cfg.blind_indicator && p.blind) add(pl.player_esp_placements_status_indicators, 4, "BLIND", col_a(cfg.blind_indicator_color, fade), true);
        if (cfg.reload_indicator && p.reloading) add(pl.player_esp_placements_status_indicators, 4, "RELOAD", col_a(cfg.reload_indicator_color, fade), true);
        if (cfg.spawn_protection_indicator && p.spawn_protect) add(pl.player_esp_placements_status_indicators, 4, "SPAWN", col_a(cfg.spawn_protection_indicator_color, fade), true);
        if (cfg.name && !p.name.empty()) add(pl.player_esp_placements_name_avatar, 1, p.name.c_str(), col_a(cfg.name_color, fade), false, cfg.avatar != 0);
        else if (cfg.avatar) add(pl.player_esp_placements_name_avatar, 1, "", col_a(cfg.name_color, fade), false, true);

        float pushed[4] = {0, 0, 0, 0};
        {
            const float bth = std::max(3.0f, (mx.x - mn.x) * 0.07f);
            int n[4] = {0, 0, 0, 0};
            if (p.has_vitals && cfg.health_bar && p.hp >= 0) ++n[std::clamp(cfg.health_bar_position, 0, 3)];
            if (p.has_vitals && cfg.armor_bar && p.armor > 0) ++n[std::clamp(cfg.armor_bar_position, 0, 3)];
            for (int i = 0; i < 4; ++i) if (n[i]) pushed[i] = 3.0f + float(n[i]) * (bth + 2.0f);
        }
        const float cx = (mn.x + mx.x) * 0.5f;
        const float pill_gap = std::max(4.0f * c.ui_scale, 2.0f);
        const float av_sz = std::max(ImGui::GetFontSize() * ts, 10.0f) * std::clamp(cfg.avatar_scale, 0.5f, 2.0f);
        auto emit = [&](const Line& l, ImVec2 pos, bool centered_x) -> float {
            const ImVec2 tsz = l.text[0] ? text_size(c, l.text, ts) : ImVec2{0.0f, 0.0f};
            float used_h = tsz.y;
            if (l.has_avatar) {
                if (cfg.avatar_position == 1 || !l.text[0]) { // avatar centered above text (or standalone)
                    const float ax = centered_x ? pos.x - av_sz * 0.5f : pos.x;
                    if (l.text[0]) {
                        draw_text(c, pos, l.col, l.text, ts, centered_x);
                        draw_avatar_badge(c, {ax, pos.y - av_sz - 2.0f}, av_sz, p, fade);
                        used_h = tsz.y + av_sz + 2.0f;
                    } else {
                        draw_avatar_badge(c, {ax, pos.y}, av_sz, p, fade);
                        used_h = av_sz;
                    }
                    return used_h;
                } else { // avatar before name
                    const float tot = av_sz + 4.0f + tsz.x;
                    const float ax = centered_x ? pos.x - tot * 0.5f : pos.x;
                    const float row_h = std::max(av_sz, tsz.y);
                    draw_avatar_badge(c, {ax, pos.y + (row_h - av_sz) * 0.5f}, av_sz, p, fade);
                    draw_text(c, {ax + av_sz + 4.0f, pos.y + (row_h - tsz.y) * 0.5f}, l.col, l.text, ts, false);
                    return row_h;
                }
            }
            if (l.pill) {
                draw_status_pill(c, pos, l.col, l.text, ts, fade, centered_x);
                return tsz.y + pill_gap;
            }
            draw_text(c, pos, l.col, l.text, ts, centered_x);
            return tsz.y;
        };
        {   // top: grows upwards
            float y = mn.y - 2.0f - pushed[3];
            for (const Line& l : stack[1]) {
                const float h_line = l.text[0] ? text_size(c, l.text, ts).y : 0.0f;
                const float h_row = l.has_avatar ? (cfg.avatar_position == 1 && l.text[0] ? h_line + av_sz + 2.0f : std::max(av_sz, h_line))
                                               : (l.pill ? h_line + pill_gap : h_line);
                y -= h_row;
                const ImVec2 base = (l.has_avatar && cfg.avatar_position == 1 && l.text[0]) ? ImVec2{cx, y + av_sz + 2.0f} : ImVec2{cx, y};
                emit(l, base, true);
            }
        }
        {   // bottom: grows downwards
            float y = mx.y + 2.0f + pushed[2];
            for (const Line& l : stack[2]) y += emit(l, (l.has_avatar && cfg.avatar_position == 1 && l.text[0]) ? ImVec2{cx, y + av_sz + 2.0f} : ImVec2{cx, y}, true);
        }
        {   // left
            float y = mn.y;
            for (const Line& l : stack[3]) {
                const float w_row = (l.text[0] ? text_size(c, l.text, ts).x : 0.0f) + (l.has_avatar && cfg.avatar_position == 0 ? av_sz + 4.0f : 0.0f);
                y += emit(l, {mn.x - 4.0f - pushed[0] - std::max(w_row, l.has_avatar ? av_sz : 0.0f), y}, false);
            }
        }
        {   // right
            float y = mn.y;
            for (const Line& l : stack[4]) y += emit(l, {mx.x + 4.0f + pushed[1], y}, false);
        }
    }
    return drawn;
}

}  // namespace esp
